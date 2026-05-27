#include "wifi_manager.h"

#include <stdio.h>
#include <string.h>
#include <time.h>
#include <sys/time.h>

#include "esp_event.h"
#include "event_bus.h"
#include "event_types.h"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "lwip/ip4_addr.h"
#include "esp_netif_sntp.h"
#include "nvs_config.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "wifi_manager";
static wifi_state_t s_state = {
    .status = WIFI_STATUS_UNINITIALIZED,
    .ssid = "",
    .ap_ssid = "",
    .rssi = -127,
    .last_disconnect_reason = 0,
    .ipv4 = "0.0.0.0",
    .ap_ipv4 = "192.168.4.1",
    .provisioning_enabled = false,
    .credentials_available = false,
};
static bool s_netif_ready;
static bool s_wifi_driver_ready;
static bool s_wifi_started;
static esp_event_handler_instance_t s_wifi_event_instance;
static esp_event_handler_instance_t s_ip_event_instance;
static esp_netif_t *s_sta_netif;
static esp_netif_t *s_ap_netif;

static void wifi_publish_status_event(void);

static void wifi_event_handler(void *arg, esp_event_base_t event_base, int32_t event_id, void *event_data)
{
    (void)arg;

    if ((event_base == WIFI_EVENT) && (event_id == WIFI_EVENT_STA_START)) {
        s_state.status = WIFI_STATUS_INITIALIZED;
        wifi_publish_status_event();
    } else if ((event_base == WIFI_EVENT) && (event_id == WIFI_EVENT_STA_DISCONNECTED)) {
        wifi_event_sta_disconnected_t *disconnected = (wifi_event_sta_disconnected_t *)event_data;
        s_state.status = s_state.credentials_available ? WIFI_STATUS_DISCONNECTED : WIFI_STATUS_PROVISIONING;
        s_state.rssi = -127;
        s_state.last_disconnect_reason = 0;
        snprintf(s_state.ipv4, sizeof(s_state.ipv4), "%s", "0.0.0.0");
        if (disconnected != NULL) {
            s_state.last_disconnect_reason = disconnected->reason;
            ESP_LOGW(TAG, "WiFi disconnected, reason=%d", disconnected->reason);
        }
        wifi_publish_status_event();
    } else if ((event_base == WIFI_EVENT) && (event_id == WIFI_EVENT_AP_START)) {
        if (!s_state.credentials_available) {
            s_state.status = WIFI_STATUS_PROVISIONING;
        }
        wifi_publish_status_event();
    } else if ((event_base == WIFI_EVENT) && (event_id == WIFI_EVENT_STA_CONNECTED)) {
        s_state.status = WIFI_STATUS_CONNECTING;
        wifi_publish_status_event();
    } else if ((event_base == IP_EVENT) && (event_id == IP_EVENT_STA_GOT_IP)) {
        ip_event_got_ip_t *event = (ip_event_got_ip_t *)event_data;
        s_state.status = WIFI_STATUS_CONNECTED;
        if (event != NULL) {
            esp_ip4addr_ntoa(&event->ip_info.ip, s_state.ipv4, sizeof(s_state.ipv4));
        }
        wifi_ap_record_t ap_info;
        if (esp_wifi_sta_get_ap_info(&ap_info) == ESP_OK) {
            s_state.rssi = ap_info.rssi;
        }
        wifi_config_t wifi_config = { 0 };
        if (esp_wifi_get_config(WIFI_IF_STA, &wifi_config) == ESP_OK) {
            (void)nvs_save_wifi_config((const char *)wifi_config.sta.ssid, (const char *)wifi_config.sta.password);
        }
        s_state.credentials_available = true;
        s_state.last_disconnect_reason = 0;
        
        // 启动时间同步（TLS 握手需要准确的系统时间）
        // 先使用 SNTP，失败时使用硬编码时间作为备选
        time_t before_sync = time(NULL);
        ESP_LOGI(TAG, "System time before SNTP: %lld (1970-based)", (long long)before_sync);
        
        esp_sntp_config_t sntp_config = ESP_NETIF_SNTP_DEFAULT_CONFIG("pool.ntp.org");
        sntp_config.smooth_sync = false;  // 禁用平滑同步，防止后台任务干扰
        sntp_config.wait_for_sync = pdMS_TO_TICKS(60000);  // 增加到 60 秒，某些网络可能较慢
        ESP_LOGI(TAG, "SNTP: waiting up to 60s for sync from pool.ntp.org");
        
        esp_netif_sntp_init(&sntp_config);
        
        // 等待 SNTP 完成同步
        int sync_wait_count = 0;
        while ((time(NULL) < 86400) && (sync_wait_count < 120)) {  // 最多等 60 秒
            vTaskDelay(pdMS_TO_TICKS(500));
            sync_wait_count++;
        }
        
        time_t after_sntp = time(NULL);
        if (after_sntp < 86400) {
            ESP_LOGW(TAG, "SNTP sync failed or timed out after %.1fs, time=%lld", sync_wait_count * 0.5, (long long)after_sntp);
            
            // SNTP 失败，使用硬编码时间作为备选
            struct timeval fallback_time = {.tv_sec = 1711270000, .tv_usec = 0};
            int set_result = settimeofday(&fallback_time, NULL);
            time_t fallback_check = time(NULL);
            
            ESP_LOGI(TAG, "SNTP failed - FALLBACK: settime result=%d, new time=%lld", set_result, (long long)fallback_check);
            
            if (fallback_check >= 86400) {
                after_sntp = fallback_check;
            }
        } else {
            ESP_LOGI(TAG, "SNTP sync success: %lld", (long long)after_sntp);
        }
        
        // 确保时间有效后再停止 SNTP
        esp_netif_sntp_deinit();
        ESP_LOGI(TAG, "SNTP daemon stopped, final time: %lld", (long long)after_sntp);
        
        wifi_publish_status_event();
    }
}

static void wifi_publish_status_event(void)
{
    app_event_t event = {
        .id = APP_EVENT_WIFI_STATUS_CHANGED,
        .payload = &s_state,
        .payload_size = sizeof(s_state),
    };
    (void)event_bus_publish(&event, 0U);
}

esp_err_t wifi_init(void)
{
    if (!s_netif_ready) {
        ESP_RETURN_ON_ERROR(esp_netif_init(), TAG, "esp_netif_init failed");
        esp_err_t loop_err = esp_event_loop_create_default();
        if ((loop_err != ESP_OK) && (loop_err != ESP_ERR_INVALID_STATE)) {
            return loop_err;
        }
        if (loop_err == ESP_ERR_INVALID_STATE) {
            ESP_LOGW(TAG, "default event loop already exists");
        }
        s_sta_netif = esp_netif_create_default_wifi_sta();
        s_ap_netif = esp_netif_create_default_wifi_ap();
        s_netif_ready = true;
    }

    if (!s_wifi_driver_ready) {
        wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
        ESP_RETURN_ON_ERROR(esp_wifi_init(&cfg), TAG, "esp_wifi_init failed");
        ESP_RETURN_ON_ERROR(esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler, NULL, &s_wifi_event_instance), TAG, "register wifi event failed");
        ESP_RETURN_ON_ERROR(esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &wifi_event_handler, NULL, &s_ip_event_instance), TAG, "register ip event failed");
        s_wifi_driver_ready = true;
    }

    s_state.status = WIFI_STATUS_INITIALIZED;
    ESP_LOGI(TAG, "WiFi manager initialized");
    wifi_publish_status_event();
    return ESP_OK;
}

esp_err_t wifi_start_provisioning_ap(const char *ssid, const char *password)
{
    wifi_config_t ap_config = { 0 };
    esp_netif_ip_info_t ip_info;

    ESP_RETURN_ON_FALSE(s_wifi_driver_ready, ESP_ERR_INVALID_STATE, TAG, "wifi driver not initialized");
    ESP_RETURN_ON_FALSE(ssid != NULL, ESP_ERR_INVALID_ARG, TAG, "ap ssid is null");
    ESP_RETURN_ON_FALSE(password != NULL, ESP_ERR_INVALID_ARG, TAG, "ap password is null");

    strncpy((char *)ap_config.ap.ssid, ssid, sizeof(ap_config.ap.ssid) - 1U);
    strncpy((char *)ap_config.ap.password, password, sizeof(ap_config.ap.password) - 1U);
    ap_config.ap.ssid_len = strlen(ssid);
    ap_config.ap.channel = 1;
    ap_config.ap.max_connection = 4;
    ap_config.ap.authmode = (strlen(password) == 0U) ? WIFI_AUTH_OPEN : WIFI_AUTH_WPA_WPA2_PSK;

    ESP_RETURN_ON_ERROR(esp_wifi_set_mode(WIFI_MODE_APSTA), TAG, "set apsta mode failed");
    ESP_RETURN_ON_ERROR(esp_wifi_set_config(WIFI_IF_AP, &ap_config), TAG, "set ap config failed");
    if (!s_wifi_started) {
        ESP_RETURN_ON_ERROR(esp_wifi_start(), TAG, "wifi start failed");
        s_wifi_started = true;
    }

    s_state.provisioning_enabled = true;
    s_state.credentials_available = false;
    s_state.ssid[0] = '\0';
    s_state.last_disconnect_reason = 0;
    strncpy(s_state.ap_ssid, ssid, sizeof(s_state.ap_ssid) - 1U);
    s_state.ap_ssid[sizeof(s_state.ap_ssid) - 1U] = '\0';
    if ((s_ap_netif != NULL) && (esp_netif_get_ip_info(s_ap_netif, &ip_info) == ESP_OK)) {
        esp_ip4addr_ntoa(&ip_info.ip, s_state.ap_ipv4, sizeof(s_state.ap_ipv4));
    } else {
        snprintf(s_state.ap_ipv4, sizeof(s_state.ap_ipv4), "%s", "192.168.4.1");
    }
    s_state.status = WIFI_STATUS_PROVISIONING;
    wifi_publish_status_event();
    return ESP_OK;
}

static bool wifi_sta_has_ipv4(void)
{
    esp_netif_ip_info_t ip_info;

    if (s_sta_netif == NULL) {
        return false;
    }
    if (esp_netif_get_ip_info(s_sta_netif, &ip_info) != ESP_OK) {
        return false;
    }

    return ip_info.ip.addr != 0U;
}

bool wifi_sta_link_up(void)
{
    if (s_state.status == WIFI_STATUS_CONNECTED) {
        return true;
    }

    if (!s_wifi_driver_ready) {
        return false;
    }

    wifi_ap_record_t ap_info;
    if (esp_wifi_sta_get_ap_info(&ap_info) != ESP_OK) {
        return false;
    }

    return wifi_sta_has_ipv4();
}

esp_err_t wifi_refresh_sta_status(void)
{
    wifi_ap_record_t ap_info;

    ESP_RETURN_ON_FALSE(s_wifi_driver_ready, ESP_ERR_INVALID_STATE, TAG, "wifi driver not initialized");

    if (!wifi_sta_has_ipv4()) {
        return ESP_ERR_INVALID_STATE;
    }

    if (s_sta_netif != NULL) {
        esp_netif_ip_info_t ip_info;
        if (esp_netif_get_ip_info(s_sta_netif, &ip_info) == ESP_OK) {
            esp_ip4addr_ntoa(&ip_info.ip, s_state.ipv4, sizeof(s_state.ipv4));
        }
    }

    if (esp_wifi_sta_get_ap_info(&ap_info) == ESP_OK) {
        s_state.rssi = ap_info.rssi;
    }

    if (s_state.status != WIFI_STATUS_CONNECTED) {
        s_state.status = WIFI_STATUS_CONNECTED;
        wifi_publish_status_event();
        ESP_LOGI(TAG, "WiFi STA status refreshed (ipv4=%s)", s_state.ipv4);
    }

    return ESP_OK;
}

esp_err_t wifi_stop_provisioning_ap(void)
{
    ESP_RETURN_ON_FALSE(s_wifi_driver_ready, ESP_ERR_INVALID_STATE, TAG, "wifi driver not initialized");
    s_state.provisioning_enabled = false;
    s_state.ap_ssid[0] = '\0';
    snprintf(s_state.ap_ipv4, sizeof(s_state.ap_ipv4), "%s", "0.0.0.0");
    ESP_RETURN_ON_ERROR(esp_wifi_set_mode(WIFI_MODE_STA), TAG, "set sta mode failed");

    if (wifi_sta_link_up()) {
        (void)wifi_refresh_sta_status();
    } else {
        s_state.status = WIFI_STATUS_INITIALIZED;
        wifi_publish_status_event();
    }

    return ESP_OK;
}

esp_err_t wifi_scan(wifi_scan_callback_t callback, void *user_ctx)
{
    uint16_t ap_count = 16U;
    wifi_ap_record_t ap_records[16];
    wifi_status_t previous_status = s_state.status;

    ESP_RETURN_ON_FALSE(s_wifi_driver_ready, ESP_ERR_INVALID_STATE, TAG, "wifi not initialized");
    s_state.status = WIFI_STATUS_SCANNING;
    wifi_publish_status_event();

    wifi_scan_config_t scan_cfg = {
        .ssid = NULL,
        .bssid = NULL,
        .channel = 0U,
        .show_hidden = true,
    };

    ESP_RETURN_ON_ERROR(esp_wifi_scan_start(&scan_cfg, true), TAG, "wifi scan failed");
    ESP_RETURN_ON_ERROR(esp_wifi_scan_get_ap_records(&ap_count, ap_records), TAG, "get ap records failed");

    if (callback != NULL) {
        for (uint16_t i = 0; i < ap_count; ++i) {
            callback((const char *)ap_records[i].ssid, ap_records[i].rssi, user_ctx);
        }
    }

    app_event_t event = {
        .id = APP_EVENT_WIFI_SCAN_COMPLETED,
    };
    (void)event_bus_publish(&event, 0U);
    s_state.status = previous_status;
    wifi_publish_status_event();
    return ESP_OK;
}

esp_err_t wifi_connect(const char *ssid, const char *password)
{
    wifi_config_t wifi_config = { 0 };

    ESP_RETURN_ON_FALSE(ssid != NULL, ESP_ERR_INVALID_ARG, TAG, "ssid is null");
    ESP_RETURN_ON_FALSE(password != NULL, ESP_ERR_INVALID_ARG, TAG, "password is null");
    ESP_RETURN_ON_FALSE(s_wifi_driver_ready, ESP_ERR_INVALID_STATE, TAG, "wifi not initialized");

    s_state.status = WIFI_STATUS_CONNECTING;
    wifi_publish_status_event();

    strncpy(s_state.ssid, ssid, sizeof(s_state.ssid) - 1U);
    s_state.ssid[sizeof(s_state.ssid) - 1U] = '\0';
    s_state.credentials_available = true;
    s_state.last_disconnect_reason = 0;
    snprintf(s_state.ipv4, sizeof(s_state.ipv4), "%s", "0.0.0.0");
    strncpy((char *)wifi_config.sta.ssid, ssid, sizeof(wifi_config.sta.ssid) - 1U);
    strncpy((char *)wifi_config.sta.password, password, sizeof(wifi_config.sta.password) - 1U);
    wifi_config.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;
    wifi_config.sta.pmf_cfg.capable = true;
    wifi_config.sta.pmf_cfg.required = false;

    ESP_RETURN_ON_ERROR(esp_wifi_set_mode(s_state.provisioning_enabled ? WIFI_MODE_APSTA : WIFI_MODE_STA), TAG, "set sta mode failed");
    ESP_RETURN_ON_ERROR(esp_wifi_set_config(WIFI_IF_STA, &wifi_config), TAG, "set wifi config failed");
    if (!s_wifi_started) {
        ESP_RETURN_ON_ERROR(esp_wifi_start(), TAG, "wifi start failed");
        s_wifi_started = true;
    }
    ESP_RETURN_ON_ERROR(esp_wifi_set_ps(WIFI_PS_NONE), TAG, "disable wifi power save failed");
    ESP_LOGI(TAG, "WiFi power save disabled for stable TLS/WebSocket traffic");
    ESP_RETURN_ON_ERROR(esp_wifi_connect(), TAG, "wifi connect failed");
    return ESP_OK;
}

esp_err_t wifi_disconnect(void)
{
    ESP_RETURN_ON_FALSE(s_state.status != WIFI_STATUS_UNINITIALIZED, ESP_ERR_INVALID_STATE, TAG, "wifi not initialized");
    ESP_RETURN_ON_ERROR(esp_wifi_disconnect(), TAG, "wifi disconnect failed");
    s_state.status = WIFI_STATUS_DISCONNECTED;
    snprintf(s_state.ipv4, sizeof(s_state.ipv4), "%s", "0.0.0.0");
    wifi_publish_status_event();
    return ESP_OK;
}

wifi_status_t wifi_get_status(void)
{
    return s_state.status;
}

const char *wifi_get_ipv4_address(void)
{
    return s_state.ipv4;
}

const char *wifi_get_ap_ipv4_address(void)
{
    return s_state.ap_ipv4;
}

const char *wifi_get_provisioning_ssid(void)
{
    return s_state.ap_ssid;
}

const wifi_state_t *wifi_get_state(void)
{
    return &s_state;
}
