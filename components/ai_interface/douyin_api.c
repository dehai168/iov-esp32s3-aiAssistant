#include "douyin_api.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/time.h>

#include "esp_sntp.h"

#include "api_config.h"
#include "audio_playback.h"
#include "config.h"
#include "config_user.h"
#include "douyin_protocol_utils.h"
#include "douyin_session_utils.h"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_system.h"
#include "event_bus.h"
#include "event_types.h"
#include "rtd_protocol.h"
#include "websocket_client.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

enum {
    DOUYIN_EVENT_START_CONNECTION = 1,
    DOUYIN_EVENT_FINISH_CONNECTION = 2,
    DOUYIN_EVENT_START_SESSION = 100,
    DOUYIN_EVENT_FINISH_SESSION = 102,
    DOUYIN_EVENT_TASK_REQUEST = 200,
    DOUYIN_EVENT_SAY_HELLO = 300,
    DOUYIN_EVENT_ASR_INFO = 450,
    DOUYIN_EVENT_TTS_RESPONSE = 352,
    DOUYIN_EVENT_TTS_SENTENCE_START = 350,
    DOUYIN_EVENT_TTS_SENTENCE_END = 351,
    DOUYIN_EVENT_TTS_ENDED = 359,
    DOUYIN_EVENT_ASR_RESPONSE = 451,
    DOUYIN_EVENT_ASR_ENDED = 459,
    DOUYIN_EVENT_CHAT_RESPONSE = 550,
    DOUYIN_EVENT_CHAT_ENDED = 559,
};

static const char *TAG = "douyin_api";
static bool s_initialized;
static bool s_connection_requested;
static bool s_session_requested;
static bool s_connection_started;
static bool s_session_started;
static bool s_tts_stream_active;
static volatile bool s_disconnect_pending;
static uint32_t s_session_counter;
static uint32_t s_audio_tx_counter;
static int32_t s_audio_sequence;
static char s_last_text[512];
static char s_session_id[37];
static char s_start_session_json[768];

enum {
    DOUYIN_CONNECTION_EVENT_GRACE_MS = 8000,
    DOUYIN_SESSION_EVENT_TIMEOUT_MS = 20000,
};

static size_t douyin_calculate_frame_size(uint8_t flags, size_t session_id_size, size_t payload_size)
{
    size_t optional_size = 0U;

    if ((flags & 0x03U) != 0U) {
        optional_size += 4U;
    }
    if ((flags & 0x04U) != 0U) {
        optional_size += 4U;
    }
    if (session_id_size > 0U) {
        optional_size += 4U + session_id_size;
    }

    return 4U + optional_size + 4U + payload_size;
}

static esp_err_t douyin_wait_for_flag(const bool *flag, uint32_t timeout_ms, const char *what, bool require_ws_connected)
{
    ESP_RETURN_ON_FALSE(flag != NULL, ESP_ERR_INVALID_ARG, TAG, "flag is null");

    for (uint32_t elapsed_ms = 0; elapsed_ms < timeout_ms; elapsed_ms += 20U) {
        if (*flag) {
            ESP_LOGI(TAG, "%s acknowledged after %lu ms", what, (unsigned long)elapsed_ms);
            return ESP_OK;
        }
        if (require_ws_connected && !ws_get_state()->connected) {
            ESP_LOGE(TAG, "websocket disconnected while waiting for %s after %lu ms", what, (unsigned long)elapsed_ms);
            return ESP_FAIL;
        }
        vTaskDelay(pdMS_TO_TICKS(20U));
    }

    ESP_LOGE(TAG, "timed out waiting for %s after %lu ms", what, (unsigned long)timeout_ms);
    return ESP_ERR_TIMEOUT;
}

static void douyin_generate_session_id(char *buffer, size_t buffer_size)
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

static void douyin_publish_event(app_event_id_t event_id, void *payload, uint32_t payload_size)
{
    app_event_t event = {
        .id = event_id,
        .payload = payload,
        .payload_size = payload_size,
    };
    uint32_t timeout_ms = 0U;

    if ((event_id == APP_EVENT_AI_SESSION_STARTED) ||
        (event_id == APP_EVENT_AI_SESSION_STOPPED) ||
        (event_id == APP_EVENT_SYSTEM_ERROR)) {
        timeout_ms = 50U;
    }

    esp_err_t err = event_bus_publish(&event, timeout_ms);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "publish event %d failed: %s", (int)event_id, esp_err_to_name(err));
    }
}

static void douyin_handle_session_lost(const char *reason)
{
    if (!s_session_started && !s_connection_started) {
        return;
    }

    ESP_LOGW(TAG, "session lost: %s", (reason != NULL) ? reason : "unknown");
    s_session_started = false;
    s_session_requested = false;
    s_connection_started = false;
    s_connection_requested = false;
    s_tts_stream_active = false;
    (void)audio_playback_stop();
    douyin_publish_event(APP_EVENT_AI_SESSION_STOPPED, NULL, 0U);
    s_disconnect_pending = true;
}

void douyin_process_pending(void)
{
    if (!s_disconnect_pending) {
        return;
    }

    s_disconnect_pending = false;
    (void)ws_disconnect();
}

static void douyin_handle_server_message(const uint8_t *data, size_t len, void *user_ctx)
{
    rtd_message_t message = { 0 };
    char decoded_text[512];
    size_t payload_len;
    uint32_t session_actions;

    (void)user_ctx;
    if (rtd_unpack_message(data, len, &message) != ESP_OK) {
        size_t dump_len = (len < 16U) ? len : 16U;
        char hex_dump[16U * 3U + 1U] = {0};
        size_t cursor = 0U;

        for (size_t i = 0; i < dump_len; ++i) {
            cursor += (size_t)snprintf(&hex_dump[cursor], sizeof(hex_dump) - cursor, "%02X ", data[i]);
            if (cursor >= sizeof(hex_dump)) {
                break;
            }
        }
        ESP_LOGW(TAG, "drop invalid server frame len=%zu head=%s", len, hex_dump);
        return;
    }

    if ((message.type == RTD_MESSAGE_AUDIO_ONLY_RESPONSE) &&
        (message.event_id == DOUYIN_EVENT_TTS_RESPONSE) &&
        (message.payload != NULL) &&
        (message.payload_size >= sizeof(int16_t))) {
        if (!s_tts_stream_active) {
            ESP_LOGI(TAG, "tts audio stream started");
            s_tts_stream_active = true;
        }
        (void)audio_playback_start();
        (void)audio_playback_write_tts_pcm((const int16_t *)message.payload,
                                           message.payload_size / sizeof(int16_t),
                                           APP_AI_TTS_SAMPLE_RATE_HZ);
        return;
    }

    /* Log server error frames (type 0xF) regardless of serialization format.
     * These carry rejection/close reasons we must not silently drop. */
    if (message.type == RTD_MESSAGE_ERROR) {
        if ((message.serialization == 0x01U) && (message.payload != NULL) && (message.payload_size > 0U)) {
            size_t err_len = (message.payload_size < sizeof(decoded_text)) ? message.payload_size : sizeof(decoded_text) - 1U;
            memcpy(decoded_text, message.payload, err_len);
            decoded_text[err_len] = '\0';
            ESP_LOGE(TAG, "server error frame: code=%lu, payload=%s", (unsigned long)message.error_code, decoded_text);
        } else {
            ESP_LOGE(TAG, "server error frame: code=%lu, serialization=%u, payload_size=%zu",
                     (unsigned long)message.error_code, message.serialization, message.payload_size);
        }
        douyin_handle_session_lost("server error frame");
        return;
    }

    if ((message.serialization != 0x01U) || (message.payload == NULL) || (message.payload_size == 0U)) {
        ESP_LOGD(TAG, "drop non-JSON server frame: type=0x%x event_id=%lu serialization=%u size=%zu",
                 (unsigned)message.type, (unsigned long)message.event_id, message.serialization, message.payload_size);
        return;
    }

    payload_len = message.payload_size;
    if (payload_len >= sizeof(decoded_text)) {
        payload_len = sizeof(decoded_text) - 1U;
    }
    memcpy(decoded_text, message.payload, payload_len);
    decoded_text[payload_len] = '\0';

    session_actions = douyin_apply_session_event(message.event_id, &s_connection_started, &s_session_started);
    if ((session_actions & DOUYIN_SESSION_ACTION_CONNECTION_STARTED) != 0U) {
        ESP_LOGI(TAG, "doubao connection started");
    }
    if ((session_actions & DOUYIN_SESSION_ACTION_SESSION_STARTED) != 0U) {
        ESP_LOGI(TAG, "doubao session started");
        douyin_publish_event(APP_EVENT_AI_SESSION_STARTED, NULL, 0U);
    }
    if ((session_actions & DOUYIN_SESSION_ACTION_SESSION_STOPPED) != 0U) {
        ESP_LOGI(TAG, "doubao session stopped by event %lu", (unsigned long)message.event_id);
        (void)audio_playback_stop();
        douyin_publish_event(APP_EVENT_AI_SESSION_STOPPED, NULL, 0U);
    }
    if ((session_actions & DOUYIN_SESSION_ACTION_CONNECTION_STOPPED) != 0U) {
        ESP_LOGW(TAG, "doubao connection closed by event %lu", (unsigned long)message.event_id);
    }
    if ((session_actions & DOUYIN_SESSION_ACTION_ERROR) != 0U) {
        ESP_LOGE(TAG, "doubao error event %lu: %s", (unsigned long)message.event_id, decoded_text);
        s_tts_stream_active = false;
        s_session_requested = false;
        s_disconnect_pending = true;
    }

    switch (message.event_id) {
    case DOUYIN_EVENT_ASR_INFO:
        ESP_LOGI(TAG, "asr info: %s", decoded_text);
        break;
    case DOUYIN_EVENT_CHAT_RESPONSE:
        if (douyin_extract_json_string_field(decoded_text, "\"content\"", s_last_text, sizeof(s_last_text))) {
            ESP_LOGI(TAG, "chat: %s", s_last_text);
            douyin_publish_event(APP_EVENT_AI_TEXT_RECEIVED, s_last_text, (uint32_t)strlen(s_last_text));
        } else {
            ESP_LOGI(TAG, "chat event: %s", decoded_text);
        }
        break;
    case DOUYIN_EVENT_ASR_RESPONSE:
        if (douyin_extract_json_string_field(decoded_text, "\"text\"", s_last_text, sizeof(s_last_text))) {
            ESP_LOGI(TAG, "asr: %s", s_last_text);
        } else {
            ESP_LOGI(TAG, "asr event: %s", decoded_text);
        }
        break;
    case DOUYIN_EVENT_ASR_ENDED:
        ESP_LOGI(TAG, "asr ended");
        break;
    case DOUYIN_EVENT_TTS_SENTENCE_START:
        ESP_LOGI(TAG, "tts sentence start: %s", decoded_text);
        break;
    case DOUYIN_EVENT_TTS_SENTENCE_END:
        ESP_LOGI(TAG, "tts sentence end: %s", decoded_text);
        break;
    case DOUYIN_EVENT_TTS_ENDED:
        if (s_tts_stream_active) {
            ESP_LOGI(TAG, "tts audio stream ended");
            s_tts_stream_active = false;
        }
        (void)audio_playback_stop();
        break;
    case DOUYIN_EVENT_CHAT_ENDED:
        ESP_LOGI(TAG, "chat ended: %s", decoded_text);
        break;
    default:
        if (session_actions == DOUYIN_SESSION_ACTION_NONE) {
            ESP_LOGD(TAG, "ignore doubao event %lu", (unsigned long)message.event_id);
        }
        break;
    }
}

static esp_err_t douyin_send_json_event(uint32_t event_id, const char *json, const char *session_id)
{
    const uint8_t flags = 0x04U;
    size_t session_id_size = (session_id != NULL) ? strlen(session_id) : 0U;
    size_t payload_size = (json != NULL) ? strlen(json) : 0U;
    size_t frame_size = douyin_calculate_frame_size(flags, session_id_size, payload_size);
    uint8_t *frame = (uint8_t *)malloc(frame_size);
    size_t written = 0U;
    rtd_message_t message = {
        .type = RTD_MESSAGE_FULL_CLIENT,
        .flags = flags,
        .serialization = 0x01U,
        .compression = 0x00U,
        .sequence = 0,
        .event_id = event_id,
        .session_id = (const uint8_t *)session_id,
        .session_id_size = session_id_size,
        .payload = (const uint8_t *)json,
        .payload_size = payload_size,
    };
    esp_err_t err;

    ESP_RETURN_ON_FALSE(frame != NULL, ESP_ERR_NO_MEM, TAG, "allocate json frame failed");
    err = rtd_pack_message(&message, frame, frame_size, &written);
    if (err == ESP_OK) {
        ESP_LOGI(TAG,
                 "tx json event=%lu session=%s payload_bytes=%zu frame_bytes=%zu",
                 (unsigned long)event_id,
                 (session_id != NULL) ? session_id : "-",
                 payload_size,
                 written);
        err = ws_send_message(frame, written);
    }
    free(frame);
    return err;
}

static esp_err_t douyin_send_say_hello(const char *session_id, const char *content)
{
    char payload[256];
    int written;

    ESP_RETURN_ON_FALSE(session_id != NULL, ESP_ERR_INVALID_ARG, TAG, "session id is null");
    ESP_RETURN_ON_FALSE(content != NULL, ESP_ERR_INVALID_ARG, TAG, "content is null");

    written = snprintf(payload, sizeof(payload), "{\"content\":\"%s\"}", content);
    ESP_RETURN_ON_FALSE((written > 0) && ((size_t)written < sizeof(payload)),
                        ESP_ERR_INVALID_SIZE,
                        TAG,
                        "say hello payload truncated");
    return douyin_send_json_event(DOUYIN_EVENT_SAY_HELLO, payload, session_id);
}

static esp_err_t douyin_send_audio_event(const uint8_t *buffer, size_t size)
{
    /* Align with the official Go example:
     * AudioOnlyClient + WithEvent(event=200) + SessionID + Raw PCM payload.
     * No sequence field is attached for upstream audio chunks. */
    const uint8_t flags = 0x04U;
    size_t session_id_size = (s_session_id[0] != '\0') ? strlen(s_session_id) : 0U;
    size_t frame_size = douyin_calculate_frame_size(flags, session_id_size, size);
    uint8_t *frame = (uint8_t *)malloc(frame_size);
    size_t written = 0U;
    rtd_message_t message = {
        .type = RTD_MESSAGE_AUDIO_ONLY_REQUEST,
        .flags = flags,
        .serialization = 0x00U,
        .compression = 0x00U,
        .sequence = 0,
        .event_id = DOUYIN_EVENT_TASK_REQUEST,
        .session_id = (session_id_size > 0U) ? (const uint8_t *)s_session_id : NULL,
        .session_id_size = session_id_size,
        .payload = buffer,
        .payload_size = size,
    };
    esp_err_t err;

    ESP_RETURN_ON_FALSE(frame != NULL, ESP_ERR_NO_MEM, TAG, "allocate audio frame failed");
    err = rtd_pack_message(&message, frame, frame_size, &written);
    if (err == ESP_OK) {
        s_audio_tx_counter++;
        if ((s_audio_tx_counter <= 5U) || ((s_audio_tx_counter % 25U) == 0U)) {
            ESP_LOGI(TAG,
                     "tx audio chunk #%lu flags=0x%02x event=%lu session=%s payload_bytes=%zu frame_bytes=%zu",
                     (unsigned long)s_audio_tx_counter,
                     (unsigned)flags,
                     (unsigned long)DOUYIN_EVENT_TASK_REQUEST,
                     (session_id_size > 0U) ? s_session_id : "-",
                     size,
                     written);
        }
        err = ws_send_message(frame, written);
    }
    free(frame);
    return err;
}

esp_err_t douyin_init(const char *api_key)
{
    ai_config_data_t config = *api_config_get();

    if (api_key != NULL) {
        strncpy(config.api_key, api_key, sizeof(config.api_key) - 1U);
        config.api_key[sizeof(config.api_key) - 1U] = '\0';
        (void)api_config_set(&config);
    }

    ESP_RETURN_ON_ERROR(ws_set_message_callback(douyin_handle_server_message, NULL), TAG, "set websocket callback failed");
    s_initialized = true;
    s_connection_requested = false;
    s_session_requested = false;
    s_connection_started = false;
    s_session_started = false;
    s_tts_stream_active = false;
    s_disconnect_pending = false;
    s_audio_tx_counter = 0U;
    s_audio_sequence = 1;
    memset(s_session_id, 0, sizeof(s_session_id));
    memset(s_last_text, 0, sizeof(s_last_text));
    return ESP_OK;
}

esp_err_t douyin_start_session(void)
{
    const ai_config_data_t *config = api_config_get();
    ws_auth_config_t auth = {
        .app_id = config->app_id,
        .access_key = config->api_key,
        .resource_id = config->resource_id,
        .app_key = config->app_key,
        .connect_id = config->connect_id,
    };
    ESP_RETURN_ON_FALSE(s_initialized, ESP_ERR_INVALID_STATE, TAG, "api not initialized");
    ESP_RETURN_ON_FALSE(config->app_id[0] != '\0', ESP_ERR_INVALID_STATE, TAG, "app id is empty");
    ESP_RETURN_ON_FALSE(config->api_key[0] != '\0', ESP_ERR_INVALID_STATE, TAG, "access key is empty");

    // ===== 时间设置：确保系统时间有效 =====
    // 多次验证系统时间，防止时间corruption
    time_t pre_check = time(NULL);
    ESP_LOGI(TAG, "TIME: Pre-check=%lld", (long long)pre_check);
    
    if (pre_check < 86400) {
        ESP_LOGI(TAG, "TIME: Setting hardcoded value...");
        struct timeval hardcoded_tv = {.tv_sec = 1711270000, .tv_usec = 0};
        int set_result = settimeofday(&hardcoded_tv, NULL);
        
        // 连续多次检查以验证时间设置是否稳定
        time_t t1 = time(NULL);
        vTaskDelay(pdMS_TO_TICKS(5));
        time_t t2 = time(NULL);
        vTaskDelay(pdMS_TO_TICKS(5));
        time_t t3 = time(NULL);
        
        ESP_LOGI(TAG, "TIME: settime_result=%d, checks: %lld %lld %lld", set_result, (long long)t1, (long long)t2, (long long)t3);
        
        // 检查时间稳定性（不应该在极短的间隔内变化太多）
        if ((t1 > 86400 || t2 > 86400 || t3 > 86400)) {
            if ((t2 > 0) && (t2 < 86400)) {
                ESP_LOGW(TAG, "TIME: WARNING - time unstable or corrupted (t2=%lld)", (long long)t2);
                // 再次设置时间
                struct timeval retry_tv = {.tv_sec = 1711270000, .tv_usec = 0};
                settimeofday(&retry_tv, NULL);
                vTaskDelay(pdMS_TO_TICKS(10));
            } else {
                ESP_LOGI(TAG, "TIME: OK - at least one valid");
            }
        } else {
            ESP_LOGW(TAG, "TIME: ERROR - all invalid after setting");
        }
    } else {
        ESP_LOGI(TAG, "TIME: OK - already synchronized at %lld", (long long)pre_check);
    }
    // ===== 时间设置完成 =====

    s_connection_requested = false;
    s_session_requested = false;
    s_connection_started = false;
    s_session_started = false;
    s_tts_stream_active = false;
    s_audio_tx_counter = 0U;
    s_audio_sequence = 1;

    ESP_RETURN_ON_ERROR(ws_connect(config->endpoint, &auth), TAG, "websocket connect failed");
    ESP_RETURN_ON_ERROR(douyin_send_json_event(DOUYIN_EVENT_START_CONNECTION, "{}", NULL), TAG, "send start connection failed");
    s_connection_requested = true;
    ESP_RETURN_ON_ERROR(douyin_wait_for_flag(&s_connection_started,
                                             DOUYIN_CONNECTION_EVENT_GRACE_MS,
                                             "ConnectionStarted",
                                             true),
                        TAG,
                        "wait for connection started failed");

    ++s_session_counter;
    douyin_generate_session_id(s_session_id, sizeof(s_session_id));
    ESP_RETURN_ON_FALSE(s_session_id[0] != '\0', ESP_ERR_INVALID_STATE, TAG, "generate session id failed");
    ESP_LOGI(TAG, "start session_id=%s", s_session_id);
    int written = snprintf(s_start_session_json,
                           sizeof(s_start_session_json),
                           "{\"dialog\":{\"bot_name\":\"%s\",\"system_role\":\"%s\","
                           "\"extra\":{\"input_mod\":\"%s\",\"model\":\"%s\"}},"
                           "\"asr\":{\"audio_info\":{\"format\":\"pcm\",\"sample_rate\":16000,\"channel\":1},"
                           "\"extra\":{\"end_smooth_window_ms\":1500}},"
                           "\"tts\":{\"speaker\":\"%s\",\"audio_config\":{\"format\":\"pcm_s16le\",\"sample_rate\":%lu,\"channel\":1}}}",
                           APP_AI_BOT_NAME,
                           APP_AI_SYSTEM_ROLE,
                           APP_AI_INPUT_MODE,
                           config->model[0] != '\0' ? config->model : APP_AI_MODEL,
                           APP_AI_TTS_SPEAKER,
                           (unsigned long)APP_AI_TTS_SAMPLE_RATE_HZ);
    ESP_RETURN_ON_FALSE((written > 0) && ((size_t)written < sizeof(s_start_session_json)),
                        ESP_ERR_INVALID_SIZE,
                        TAG,
                        "start session payload truncated");
    ESP_RETURN_ON_ERROR(douyin_send_json_event(DOUYIN_EVENT_START_SESSION, s_start_session_json, s_session_id), TAG, "send start session failed");
    s_session_requested = true;
    ESP_RETURN_ON_ERROR(douyin_wait_for_flag(&s_session_started,
                                             DOUYIN_SESSION_EVENT_TIMEOUT_MS,
                                             "SessionStarted",
                                             true),
                        TAG,
                        "wait for session started failed");
    ESP_RETURN_ON_ERROR(douyin_send_say_hello(s_session_id, APP_AI_GREETING_TEXT),
                        TAG,
                        "send say hello failed");
    ESP_LOGI(TAG, "SayHello sent for session_id=%s", s_session_id);
    return ESP_OK;
}

esp_err_t douyin_send_audio(const uint8_t *buffer, size_t size)
{
    ESP_RETURN_ON_FALSE(buffer != NULL, ESP_ERR_INVALID_ARG, TAG, "buffer is null");
    ESP_RETURN_ON_FALSE(s_session_started, ESP_ERR_INVALID_STATE, TAG, "session not started");
    return douyin_send_audio_event(buffer, size);
}

esp_err_t douyin_receive_response(void)
{
    douyin_process_pending();
    return ESP_OK;
}

bool douyin_is_tts_active(void)
{
    return s_tts_stream_active;
}

bool douyin_is_session_active(void)
{
    return s_session_started;
}

esp_err_t douyin_end_session(void)
{
    if (s_session_requested || s_session_started) {
        (void)douyin_send_json_event(DOUYIN_EVENT_FINISH_SESSION, "{}", s_session_id[0] != '\0' ? s_session_id : NULL);
    }
    if (s_connection_requested || s_connection_started) {
        (void)douyin_send_json_event(DOUYIN_EVENT_FINISH_CONNECTION, "{}", NULL);
    }
    douyin_publish_event(APP_EVENT_AI_SESSION_STOPPED, NULL, 0U);
    s_session_requested = false;
    s_connection_requested = false;
    s_session_started = false;
    s_connection_started = false;
    memset(s_session_id, 0, sizeof(s_session_id));
    (void)audio_playback_stop();
    s_disconnect_pending = true;
    return ESP_OK;
}
