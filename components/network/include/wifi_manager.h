#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    WIFI_STATUS_UNINITIALIZED = 0,
    WIFI_STATUS_INITIALIZED,
    WIFI_STATUS_PROVISIONING,
    WIFI_STATUS_SCANNING,
    WIFI_STATUS_CONNECTING,
    WIFI_STATUS_CONNECTED,
    WIFI_STATUS_DISCONNECTED,
} wifi_status_t;

typedef struct {
    wifi_status_t status;
    char ssid[33];
    char ap_ssid[33];
    int8_t rssi;
    int32_t last_disconnect_reason;
    char ipv4[16];
    char ap_ipv4[16];
    bool provisioning_enabled;
    bool credentials_available;
} wifi_state_t;

typedef void (*wifi_scan_callback_t)(const char *ssid, int8_t rssi, void *user_ctx);

esp_err_t wifi_init(void);
esp_err_t wifi_start_provisioning_ap(const char *ssid, const char *password);
esp_err_t wifi_stop_provisioning_ap(void);
esp_err_t wifi_scan(wifi_scan_callback_t callback, void *user_ctx);
esp_err_t wifi_connect(const char *ssid, const char *password);
esp_err_t wifi_disconnect(void);
wifi_status_t wifi_get_status(void);
bool wifi_sta_link_up(void);
esp_err_t wifi_refresh_sta_status(void);
const char *wifi_get_ipv4_address(void);
const char *wifi_get_ap_ipv4_address(void);
const char *wifi_get_provisioning_ssid(void);
const wifi_state_t *wifi_get_state(void);

#ifdef __cplusplus
}
#endif
