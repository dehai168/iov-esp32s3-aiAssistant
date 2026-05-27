#include "websocket_client.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <sys/time.h>

#include "esp_check.h"
#include "config_user.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_websocket_client.h"
#include "esp_crt_bundle.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

static websocket_client_state_t s_state = {
    .connected = false,
    .url = "",
    .heartbeat_ms = 15000U,
};
static const char *TAG = "websocket_client";
static ws_message_callback_t s_callback;
static void *s_callback_ctx;
static esp_websocket_client_handle_t s_client;
static char s_headers[512];
static char s_generated_connect_id[37];
static uint8_t s_rx_buffer[APP_AI_WS_BUFFER_SIZE];
static size_t s_rx_size;
static bool s_rx_drop_frame;
static portMUX_TYPE s_connect_state_lock = portMUX_INITIALIZER_UNLOCKED;
static QueueHandle_t s_connect_failure_queue;
static SemaphoreHandle_t s_send_mutex;

static esp_err_t ws_ensure_send_mutex(void)
{
    if (s_send_mutex != NULL) {
        return ESP_OK;
    }

    s_send_mutex = xSemaphoreCreateMutex();
    return (s_send_mutex != NULL) ? ESP_OK : ESP_ERR_NO_MEM;
}

enum {
    WS_CONNECT_MAX_ATTEMPTS = 3,
    WS_CONNECT_RETRY_DELAY_MS = 1000,
};

typedef struct {
    esp_err_t result;
    int tls_error;
    int http_status;
} ws_connect_failure_t;

typedef struct {
    bool in_progress;
    bool failure_reported;
} ws_connect_state_t;

static ws_connect_state_t s_connect_state;

static esp_err_t ws_ensure_connect_failure_queue(void)
{
    if (s_connect_failure_queue != NULL) {
        return ESP_OK;
    }

    s_connect_failure_queue = xQueueCreate(1, sizeof(ws_connect_failure_t));
    return (s_connect_failure_queue != NULL) ? ESP_OK : ESP_ERR_NO_MEM;
}

static void ws_reset_connect_status(void)
{
    portENTER_CRITICAL(&s_connect_state_lock);
    s_connect_state.in_progress = false;
    s_connect_state.failure_reported = false;
    portEXIT_CRITICAL(&s_connect_state_lock);

    if (s_connect_failure_queue != NULL) {
        xQueueReset(s_connect_failure_queue);
    }
}

static esp_err_t ws_start_connect_tracking(void)
{
    ESP_RETURN_ON_ERROR(ws_ensure_connect_failure_queue(), TAG, "create connect failure queue failed");
    xQueueReset(s_connect_failure_queue);

    portENTER_CRITICAL(&s_connect_state_lock);
    s_connect_state.in_progress = true;
    s_connect_state.failure_reported = false;
    portEXIT_CRITICAL(&s_connect_state_lock);

    return ESP_OK;
}

static void ws_finish_connect_tracking(void)
{
    portENTER_CRITICAL(&s_connect_state_lock);
    s_connect_state.in_progress = false;
    portEXIT_CRITICAL(&s_connect_state_lock);
}

static bool ws_is_connect_in_progress(void)
{
    bool in_progress;

    portENTER_CRITICAL(&s_connect_state_lock);
    in_progress = s_connect_state.in_progress;
    portEXIT_CRITICAL(&s_connect_state_lock);

    return in_progress;
}

static void ws_report_connect_failure(esp_err_t result, int http_status, int tls_error)
{
    ws_connect_failure_t failure = {
        .result = (result != ESP_OK) ? result : ESP_FAIL,
        .tls_error = tls_error,
        .http_status = http_status,
    };

    if (ws_ensure_connect_failure_queue() != ESP_OK) {
        return;
    }

    portENTER_CRITICAL(&s_connect_state_lock);
    s_connect_state.in_progress = false;
    s_connect_state.failure_reported = true;
    portEXIT_CRITICAL(&s_connect_state_lock);

    (void)xQueueOverwrite(s_connect_failure_queue, &failure);
}

static bool ws_take_connect_failure(ws_connect_failure_t *failure)
{
    if ((s_connect_failure_queue == NULL) || (failure == NULL)) {
        return false;
    }

    return xQueueReceive(s_connect_failure_queue, failure, 0) == pdTRUE;
}

static bool ws_should_retry_connect_failure(const ws_connect_failure_t *failure)
{
    if (failure == NULL) {
        return false;
    }

    if (failure->http_status != 0) {
        return false;
    }

    return true;
}

static bool ws_extract_host_from_url(const char *url, char *host_buffer, size_t host_buffer_size)
{
    const char *host_start;
    const char *host_end;

    if ((url == NULL) || (host_buffer == NULL) || (host_buffer_size < 2U)) {
        return false;
    }

    host_start = strstr(url, "://");
    host_start = (host_start != NULL) ? (host_start + 3) : url;
    if (*host_start == '\0') {
        return false;
    }

    host_end = host_start;
    while ((*host_end != '\0') && (*host_end != ':') && (*host_end != '/')) {
        host_end++;
    }

    size_t host_len = (size_t)(host_end - host_start);
    if ((host_len == 0U) || (host_len >= host_buffer_size)) {
        return false;
    }

    memcpy(host_buffer, host_start, host_len);
    host_buffer[host_len] = '\0';
    return true;
}

static void ws_log_time_samples(const char *context)
{
    time_t t1 = time(NULL);
    vTaskDelay(pdMS_TO_TICKS(5));
    time_t t2 = time(NULL);
    vTaskDelay(pdMS_TO_TICKS(5));
    time_t t3 = time(NULL);

    ESP_LOGI(TAG,
             "%s time samples: %lld %lld %lld",
             context != NULL ? context : "ws",
             (long long)t1,
             (long long)t2,
             (long long)t3);
}

static void ws_generate_uuid(char *buffer, size_t buffer_size)
{
    static const char hex_chars[] = "0123456789abcdef";
    uint8_t raw[16];

    if ((buffer == NULL) || (buffer_size < 37U)) {
        return;
    }

    for (size_t index = 0; index < sizeof(raw); index += 4U) {
        uint32_t random_value = esp_random();
        raw[index + 0U] = (uint8_t)(random_value & 0xFFU);
        raw[index + 1U] = (uint8_t)((random_value >> 8) & 0xFFU);
        raw[index + 2U] = (uint8_t)((random_value >> 16) & 0xFFU);
        raw[index + 3U] = (uint8_t)((random_value >> 24) & 0xFFU);
    }

    raw[6] = (uint8_t)((raw[6] & 0x0FU) | 0x40U);
    raw[8] = (uint8_t)((raw[8] & 0x3FU) | 0x80U);

    int written = snprintf(buffer,
                           buffer_size,
                           "%c%c%c%c%c%c%c%c-%c%c%c%c-%c%c%c%c-%c%c%c%c-%c%c%c%c%c%c%c%c%c%c%c%c",
                           hex_chars[(raw[0] >> 4) & 0x0FU], hex_chars[raw[0] & 0x0FU],
                           hex_chars[(raw[1] >> 4) & 0x0FU], hex_chars[raw[1] & 0x0FU],
                           hex_chars[(raw[2] >> 4) & 0x0FU], hex_chars[raw[2] & 0x0FU],
                           hex_chars[(raw[3] >> 4) & 0x0FU], hex_chars[raw[3] & 0x0FU],
                           hex_chars[(raw[4] >> 4) & 0x0FU], hex_chars[raw[4] & 0x0FU],
                           hex_chars[(raw[5] >> 4) & 0x0FU], hex_chars[raw[5] & 0x0FU],
                           hex_chars[(raw[6] >> 4) & 0x0FU], hex_chars[raw[6] & 0x0FU],
                           hex_chars[(raw[7] >> 4) & 0x0FU], hex_chars[raw[7] & 0x0FU],
                           hex_chars[(raw[8] >> 4) & 0x0FU], hex_chars[raw[8] & 0x0FU],
                           hex_chars[(raw[9] >> 4) & 0x0FU], hex_chars[raw[9] & 0x0FU],
                           hex_chars[(raw[10] >> 4) & 0x0FU], hex_chars[raw[10] & 0x0FU],
                           hex_chars[(raw[11] >> 4) & 0x0FU], hex_chars[raw[11] & 0x0FU],
                           hex_chars[(raw[12] >> 4) & 0x0FU], hex_chars[raw[12] & 0x0FU],
                           hex_chars[(raw[13] >> 4) & 0x0FU], hex_chars[raw[13] & 0x0FU],
                           hex_chars[(raw[14] >> 4) & 0x0FU], hex_chars[raw[14] & 0x0FU],
                           hex_chars[(raw[15] >> 4) & 0x0FU], hex_chars[raw[15] & 0x0FU]);
    if ((written <= 0) || ((size_t)written >= buffer_size)) {
        buffer[0] = '\0';
    }
}

static bool ws_is_uuid_like(const char *value)
{
    static const int group_lengths[] = {8, 4, 4, 4, 12};
    int group_index = 0;
    int group_pos = 0;

    if (value == NULL || value[0] == '\0') {
        return false;
    }

    for (const char *cursor = value; *cursor != '\0'; ++cursor) {
        char current = *cursor;
        if (current == '-') {
            if (group_index >= 4 || group_pos != group_lengths[group_index]) {
                return false;
            }
            group_index++;
            group_pos = 0;
            continue;
        }

        if (!(((current >= '0') && (current <= '9')) ||
              ((current >= 'a') && (current <= 'f')) ||
              ((current >= 'A') && (current <= 'F')))) {
            return false;
        }

        group_pos++;
        if (group_pos > group_lengths[group_index]) {
            return false;
        }
    }

    return (group_index == 4) && (group_pos == group_lengths[4]);
}

static void ws_event_handler(void *handler_args, esp_event_base_t base, int32_t event_id, void *event_data)
{
    (void)handler_args;
    (void)base;

    if (event_id == WEBSOCKET_EVENT_CONNECTED) {
        s_state.connected = true;
        ws_finish_connect_tracking();
        ESP_LOGI(TAG, "websocket connected");
        return;
    }
    if ((event_id == WEBSOCKET_EVENT_DISCONNECTED) || (event_id == WEBSOCKET_EVENT_CLOSED)) {
        s_state.connected = false;
        if (ws_is_connect_in_progress()) {
            ws_report_connect_failure(ESP_FAIL, 0, 0);
        }
        ESP_LOGW(TAG, "websocket disconnected");
        return;
    }
    if (event_id == WEBSOCKET_EVENT_DATA) {
        esp_websocket_event_data_t *data = (esp_websocket_event_data_t *)event_data;
        if ((data != NULL) && (data->payload_len > 0) && (data->data_len > 0)) {
            if (data->payload_offset == 0) {
                s_rx_size = 0U;
                s_rx_drop_frame = false;
            }

            if (s_rx_drop_frame) {
                if ((data->payload_offset + data->data_len) >= data->payload_len) {
                    s_rx_drop_frame = false;
                    s_rx_size = 0U;
                }
                return;
            }

            if ((s_rx_size + (size_t)data->data_len) <= sizeof(s_rx_buffer)) {
                memcpy(&s_rx_buffer[s_rx_size], data->data_ptr, (size_t)data->data_len);
                s_rx_size += (size_t)data->data_len;
            } else {
                ESP_LOGE(TAG,
                         "websocket frame too large: payload_len=%d, chunk_len=%d, rx_buf=%u",
                         data->payload_len,
                         data->data_len,
                         (unsigned)sizeof(s_rx_buffer));
                s_rx_drop_frame = true;
                s_rx_size = 0U;
                return;
            }

            if ((data->payload_offset + data->data_len) >= data->payload_len) {
                if ((s_callback != NULL) && (s_rx_size > 0U)) {
                    s_callback(s_rx_buffer, s_rx_size, s_callback_ctx);
                }
                s_rx_size = 0U;
                s_rx_drop_frame = false;
            }
        }
        return;
    }
    if (event_id == WEBSOCKET_EVENT_ERROR) {
        esp_websocket_event_data_t *data = (esp_websocket_event_data_t *)event_data;
        if (data != NULL) {
            if ((data->data_ptr != NULL) && (data->data_len > 0)) {
                int print_len = (data->data_len < 512) ? data->data_len : 512;
                bool looks_like_http = (data->data_len >= 5) && (memcmp(data->data_ptr, "HTTP/", 5) == 0);
                const char *detail_label = looks_like_http ? "WebSocket handshake response"
                                                           : "WebSocket client error detail";
                ESP_LOGE(TAG,
                         "%s (%d bytes): %.*s",
                         detail_label,
                         data->data_len,
                         print_len,
                         (const char *)data->data_ptr);
            }
            esp_websocket_error_codes_t error_handle = data->error_handle;
            int status_code = error_handle.esp_ws_handshake_status_code;
            int tls_error = 0;
            int cert_flags = 0;

            esp_err_t tls_last_err = ESP_FAIL;
            if (error_handle.error_type == WEBSOCKET_ERROR_TYPE_TCP_TRANSPORT) {
                tls_error = error_handle.esp_tls_stack_err;
                /* Guard against garbage pointer values (e.g. uninitialized stack in dispatch_event):
                 * valid mbedtls cert_verify_flags use at most 20 bits (0x000FFFFF). */
                uint32_t raw_flags = (uint32_t)error_handle.esp_tls_cert_verify_flags;
                cert_flags = (raw_flags <= 0x000FFFFFU) ? (int)raw_flags : 0;
                if (raw_flags > 0x000FFFFFU) {
                    ESP_LOGW(TAG, "cert_verify_flags=0x%08" PRIx32 " looks like a stale pointer, ignoring", raw_flags);
                }
                tls_last_err = error_handle.esp_tls_last_esp_err;
            }

            ws_report_connect_failure(tls_last_err,
                                      status_code,
                                      tls_error);
            if (status_code > 0) {
                ESP_LOGE(TAG,
                         "websocket handshake failed: http_status=%d, error_type=%d, tls_last_err=%s, tls_stack_err=%d, cert_flags=%d, sock_errno=%d",
                         status_code,
                         error_handle.error_type,
                         esp_err_to_name(error_handle.esp_tls_last_esp_err),
                         tls_error,
                         cert_flags,
                         error_handle.esp_transport_sock_errno);
                if (status_code == 401) {
                    ESP_LOGE(TAG, "401 Unauthorized: check endpoint and X-Api-* credentials/token");
                }
                return;
            }
            if (error_handle.error_type == WEBSOCKET_ERROR_TYPE_TCP_TRANSPORT) {
                ESP_LOGE(TAG,
                         "websocket transport error: tls_last_err=%s, tls_stack_err=%d, sock_errno=%d, cert_flags=%d",
                         esp_err_to_name(error_handle.esp_tls_last_esp_err),
                         tls_error,
                         error_handle.esp_transport_sock_errno,
                         cert_flags);
            } else {
                ESP_LOGE(TAG,
                         "websocket non-transport error: error_type=%d, http_status=%d",
                         error_handle.error_type,
                         status_code);
            }
            if (tls_error == 29312) {
                ESP_LOGE(TAG,
                         "TLS peer closed connection during handshake (MBEDTLS_ERR_SSL_CONN_EOF / -0x7280, cert_flags=%d, sock_errno=%d)",
                         cert_flags,
                         error_handle.esp_transport_sock_errno);
                if (cert_flags == 0) {
                    ESP_LOGW(TAG,
                             "Peer EOF arrived before local certificate verification reported an error; check time stability, TLS compatibility, and explicit host/CN settings");
                }
            } else if (tls_error == 76) {
                ESP_LOGE(TAG,
                         "TLS receive failed during handshake (MBEDTLS_ERR_NET_RECV_FAILED / -0x004C); check WiFi stability/power-save and peer-side close conditions");
            }
            if (cert_flags != 0) {
                ESP_LOGE(TAG, "TLS certificate verify flags: %d (0x%x)", cert_flags, cert_flags);
            }
            ws_log_time_samples("ws_error");
        }
        s_state.connected = false;
        ESP_LOGE(TAG, "websocket error");
    }
}

esp_err_t ws_connect(const char *url, const ws_auth_config_t *auth)
{
    char ws_host[128] = {0};

    ESP_RETURN_ON_ERROR(ws_ensure_send_mutex(), TAG, "create send mutex failed");
    ESP_RETURN_ON_FALSE(url != NULL, ESP_ERR_INVALID_ARG, "websocket_client", "url is null");
    ESP_RETURN_ON_FALSE(auth != NULL, ESP_ERR_INVALID_ARG, "websocket_client", "auth is null");
    ESP_RETURN_ON_FALSE(auth->app_id != NULL, ESP_ERR_INVALID_ARG, "websocket_client", "app id is null");
    ESP_RETURN_ON_FALSE(auth->access_key != NULL, ESP_ERR_INVALID_ARG, "websocket_client", "access key is null");
    ESP_RETURN_ON_FALSE(auth->resource_id != NULL, ESP_ERR_INVALID_ARG, "websocket_client", "resource id is null");
    ESP_RETURN_ON_FALSE(auth->app_key != NULL, ESP_ERR_INVALID_ARG, "websocket_client", "app key is null");

    // 确保系统时间在连接前有效（防止后台任务覆盖了时间）
    time_t now = time(NULL);
    if (now < 86400) {
        ESP_LOGW(TAG, "ws_connect: Time invalid (%lld), resetting...", (long long)now);
        struct timeval tv = {.tv_sec = 1711270000, .tv_usec = 0};
        settimeofday(&tv, NULL);
        
        // 多次检查确保时间设置成功（防止时间corruption）
        int retry_count = 0;
        while ((time(NULL) < 86400) && (retry_count < 5)) {
            vTaskDelay(pdMS_TO_TICKS(10));
            settimeofday(&tv, NULL);
            retry_count++;
        }
        
        now = time(NULL);
        ESP_LOGI(TAG, "ws_connect: Time reset to %lld (retries: %d)", (long long)now, retry_count);
    }
    ws_log_time_samples("ws_connect");

    if (ws_extract_host_from_url(url, ws_host, sizeof(ws_host))) {
        ESP_LOGI(TAG, "Resolved websocket host: %s", ws_host);
    } else {
        ESP_LOGW(TAG, "Failed to extract host from websocket url: %s", url);
    }

    if (s_client != NULL) {
        (void)ws_disconnect();
    }

    strncpy(s_state.url, url, sizeof(s_state.url) - 1U);
    s_state.url[sizeof(s_state.url) - 1U] = '\0';
    const char *connect_id_header = "";
    const char *connect_id_value = "";
    const char *connect_id_suffix = "";
    bool has_connect_id = (auth->connect_id != NULL) && (auth->connect_id[0] != '\0');
    bool connect_id_is_uuid = ws_is_uuid_like(auth->connect_id);

    if (has_connect_id && connect_id_is_uuid) {
        connect_id_header = "X-Api-Connect-Id: ";
        connect_id_value = auth->connect_id;
        connect_id_suffix = "\r\n";
    } else {
        ws_generate_uuid(s_generated_connect_id, sizeof(s_generated_connect_id));
        ESP_RETURN_ON_FALSE(s_generated_connect_id[0] != '\0', ESP_ERR_INVALID_STATE, "websocket_client", "generate connect id failed");
        connect_id_header = "X-Api-Connect-Id: ";
        connect_id_value = s_generated_connect_id;
        connect_id_suffix = "\r\n";
        if (has_connect_id) {
            ESP_LOGW(TAG, "Replacing non-UUID X-Api-Connect-Id '%s' with generated UUID %s", auth->connect_id, s_generated_connect_id);
        } else {
            ESP_LOGI(TAG, "Generated X-Api-Connect-Id: %s", s_generated_connect_id);
        }
    }

    int header_len = snprintf(s_headers,
                              sizeof(s_headers),
                              "User-Agent: ESP32-S3-Client/1.0\r\n"
                              "X-Api-App-ID: %s\r\n"
                              "X-Api-Access-Key: %s\r\n"
                              "X-Api-Resource-Id: %s\r\n"
                              "X-Api-App-Key: %s\r\n"
                              "%s%s%s",
                              auth->app_id,
                              auth->access_key,
                              auth->resource_id,
                              auth->app_key,
                              connect_id_header,
                              connect_id_value,
                              connect_id_suffix);
    ESP_RETURN_ON_FALSE((header_len > 0) && ((size_t)header_len < sizeof(s_headers)),
                        ESP_ERR_INVALID_SIZE,
                        "websocket_client",
                        "headers truncated");

    /* Enable verbose debug logging for HTTP/WS upgrade diagnostics */
    esp_log_level_set("transport_ws", ESP_LOG_DEBUG);
    esp_log_level_set("esp-tls", ESP_LOG_DEBUG);
    esp_log_level_set("esp-tls-mbedtls", ESP_LOG_DEBUG);

    ESP_LOGI(TAG,
             "ws_client_fingerprint=wsfix_20260327c build=%s %s",
             __DATE__,
             __TIME__);
    ESP_LOGI(TAG,
             "Connecting to %s (time=%lld, header_len=%d, net_timeout=%lu, wait_timeout=%lu, ws_buffer=%lu, ws_task_prio=%lu, ws_task_stack=%lu)",
             s_state.url,
             (long long)now,
             header_len,
             (unsigned long)APP_AI_WS_NETWORK_TIMEOUT_MS,
             (unsigned long)APP_AI_WS_WAIT_TIMEOUT_MS,
             (unsigned long)APP_AI_WS_BUFFER_SIZE,
             (unsigned long)APP_AI_WS_TASK_PRIO,
             (unsigned long)APP_AI_WS_TASK_STACK);

    esp_websocket_client_config_t cfg = {
        .uri = s_state.url,
        .host = (ws_host[0] != '\0') ? ws_host : NULL,
        .headers = s_headers,
        .disable_auto_reconnect = true,
        .network_timeout_ms = APP_AI_WS_NETWORK_TIMEOUT_MS,
        .reconnect_timeout_ms = APP_AI_WS_RECONNECT_TIMEOUT_MS,
           .task_prio = APP_AI_WS_TASK_PRIO,
           .task_stack = APP_AI_WS_TASK_STACK,
        .use_global_ca_store = false,
        .skip_cert_common_name_check = false,
        .cert_common_name = (ws_host[0] != '\0') ? ws_host : NULL,
        .crt_bundle_attach = esp_crt_bundle_attach,
        .buffer_size = APP_AI_WS_BUFFER_SIZE,
        .keep_alive_enable = true,
        .keep_alive_idle = 20,
        .keep_alive_interval = 5,
        .keep_alive_count = 3,
    };
    for (int attempt = 1; attempt <= WS_CONNECT_MAX_ATTEMPTS; ++attempt) {
        s_client = esp_websocket_client_init(&cfg);
        ESP_RETURN_ON_FALSE(s_client != NULL, ESP_FAIL, "websocket_client", "init websocket client failed");
        ESP_RETURN_ON_ERROR(esp_websocket_register_events(s_client, WEBSOCKET_EVENT_ANY, ws_event_handler, NULL),
                            "websocket_client",
                            "register websocket events failed");
        ESP_RETURN_ON_ERROR(ws_start_connect_tracking(), TAG, "start connect tracking failed");
        ESP_RETURN_ON_FALSE(esp_websocket_client_start(s_client) == ESP_OK, ESP_FAIL, "websocket_client", "start websocket client failed");

        uint32_t wait_timeout_ms = APP_AI_WS_WAIT_TIMEOUT_MS;
        for (uint32_t elapsed_ms = 0U; elapsed_ms < wait_timeout_ms; elapsed_ms += 100U) {
            if (esp_websocket_client_is_connected(s_client)) {
                s_state.connected = true;
                ESP_LOGI(TAG, "Connected after %u ms on attempt %d", elapsed_ms, attempt);
                return ESP_OK;
            }
            ws_connect_failure_t failure;
            if (ws_take_connect_failure(&failure)) {
                esp_err_t connect_err = (failure.result != ESP_OK) ? failure.result : ESP_FAIL;
                ESP_LOGW(TAG,
                         "Connect failed after %lu ms on attempt %d/%d: esp_err=%s",
                         (unsigned long)elapsed_ms,
                         attempt,
                         WS_CONNECT_MAX_ATTEMPTS,
                         esp_err_to_name(connect_err));
                ESP_LOGW(TAG,
                         "Connect failure detail: http_status=%d, tls_err_dec=%ld, tls_err_hex=0x%08lx",
                         failure.http_status,
                         (long)failure.tls_error,
                         (unsigned long)(uint32_t)failure.tls_error);
                (void)ws_disconnect();
                if ((attempt < WS_CONNECT_MAX_ATTEMPTS) && ws_should_retry_connect_failure(&failure)) {
                    ESP_LOGW(TAG,
                             "Retrying websocket connect in %u ms because the peer closed before any HTTP response",
                             (unsigned)WS_CONNECT_RETRY_DELAY_MS);
                    vTaskDelay(pdMS_TO_TICKS(WS_CONNECT_RETRY_DELAY_MS));
                    break;
                }
                return connect_err;
            }
            vTaskDelay(pdMS_TO_TICKS(100U));
        }

        if (s_client != NULL) {
            ws_finish_connect_tracking();
            (void)ws_disconnect();
        }

        if (attempt == WS_CONNECT_MAX_ATTEMPTS) {
            break;
        }

        ESP_LOGW(TAG,
                 "Connect attempt %d/%d timed out after %lu ms, retrying in %u ms",
                 attempt,
                 WS_CONNECT_MAX_ATTEMPTS,
                 (unsigned long)APP_AI_WS_WAIT_TIMEOUT_MS,
                 (unsigned)WS_CONNECT_RETRY_DELAY_MS);
        vTaskDelay(pdMS_TO_TICKS(WS_CONNECT_RETRY_DELAY_MS));
    }

    return ESP_ERR_TIMEOUT;
}

esp_err_t ws_disconnect(void)
{
    esp_websocket_client_handle_t client = s_client;

    s_state.connected = false;
    s_client = NULL;
    ws_reset_connect_status();

    if (client == NULL) {
        return ESP_OK;
    }

    if (s_send_mutex != NULL) {
        (void)xSemaphoreTake(s_send_mutex, pdMS_TO_TICKS(3000));
    }
    if (esp_websocket_client_is_connected(client)) {
        (void)esp_websocket_client_close(client, pdMS_TO_TICKS(2000));
    }
    esp_websocket_client_destroy(client);
    if (s_send_mutex != NULL) {
        (void)xSemaphoreGive(s_send_mutex);
    }
    return ESP_OK;
}

esp_err_t ws_send_message(const void *message, size_t len)
{
    esp_err_t result = ESP_OK;

    ESP_RETURN_ON_FALSE(message != NULL, ESP_ERR_INVALID_ARG, "websocket_client", "message is null");
    ESP_RETURN_ON_FALSE(len > 0U, ESP_ERR_INVALID_SIZE, "websocket_client", "message len is zero");
    ESP_RETURN_ON_FALSE(s_client != NULL, ESP_ERR_INVALID_STATE, "websocket_client", "client not initialized");
    ESP_RETURN_ON_FALSE(s_state.connected && esp_websocket_client_is_connected(s_client),
                        ESP_ERR_INVALID_STATE,
                        "websocket_client",
                        "not connected");
    ESP_RETURN_ON_ERROR(ws_ensure_send_mutex(), TAG, "create send mutex failed");
    ESP_RETURN_ON_FALSE(xSemaphoreTake(s_send_mutex, pdMS_TO_TICKS(3000)) == pdTRUE,
                        ESP_ERR_TIMEOUT,
                        "websocket_client",
                        "send mutex timeout");

    if (esp_websocket_client_send_bin(s_client, (const char *)message, len, pdMS_TO_TICKS(3000)) < 0) {
        result = ESP_FAIL;
    }

    (void)xSemaphoreGive(s_send_mutex);
    ESP_RETURN_ON_FALSE(result == ESP_OK, result, "websocket_client", "send websocket frame failed");
    return ESP_OK;
}

esp_err_t ws_set_message_callback(ws_message_callback_t callback, void *user_ctx)
{
    s_callback = callback;
    s_callback_ctx = user_ctx;
    (void)s_callback;
    (void)s_callback_ctx;
    return ESP_OK;
}

const websocket_client_state_t *ws_get_state(void)
{
    return &s_state;
}
