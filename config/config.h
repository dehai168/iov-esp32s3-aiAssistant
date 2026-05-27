#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

#define APP_DEVICE_NAME "ESP32-S3 AI Assistant"
#define APP_CONFIG_NAMESPACE "app_cfg"
#define WIFI_CONFIG_NAMESPACE "wifi_cfg"
#define APP_CONFIG_VERSION 1U

#define APP_MAX_SSID_LEN 32U
#define APP_MAX_WIFI_PASSWORD_LEN 64U
#define APP_MAX_API_KEY_LEN 128U
#define APP_MAX_API_APP_ID_LEN 32U
#define APP_MAX_API_RESOURCE_ID_LEN 64U
#define APP_MAX_API_APP_KEY_LEN 64U
#define APP_MAX_API_CONNECT_ID_LEN 64U
#define APP_MAX_API_ENDPOINT_LEN 192U
#define APP_MAX_MODEL_NAME_LEN 64U

typedef enum {
    CONFIG_LOG_LEVEL_ERROR = 0,
    CONFIG_LOG_LEVEL_WARN,
    CONFIG_LOG_LEVEL_INFO,
    CONFIG_LOG_LEVEL_DEBUG,
} config_log_level_t;

typedef struct {
    char ssid[APP_MAX_SSID_LEN + 1U];
    char password[APP_MAX_WIFI_PASSWORD_LEN + 1U];
    bool auto_connect;
} wifi_config_data_t;

typedef struct {
    char endpoint[APP_MAX_API_ENDPOINT_LEN + 1U];
    char api_key[APP_MAX_API_KEY_LEN + 1U];
    char app_id[APP_MAX_API_APP_ID_LEN + 1U];
    char resource_id[APP_MAX_API_RESOURCE_ID_LEN + 1U];
    char app_key[APP_MAX_API_APP_KEY_LEN + 1U];
    char connect_id[APP_MAX_API_CONNECT_ID_LEN + 1U];
    char model[APP_MAX_MODEL_NAME_LEN + 1U];
    uint32_t timeout_ms;
} ai_config_data_t;

typedef struct {
    uint8_t brightness;
    uint8_t font_scale;
    uint8_t animation_fps;
} ui_config_data_t;

typedef struct {
    uint32_t sample_rate_hz;
    uint8_t mic_gain;
    uint8_t speaker_volume;
} audio_config_data_t;

typedef struct {
    uint8_t red;
    uint8_t green;
    uint8_t blue;
    uint16_t effect_period_ms;
} led_config_data_t;

typedef struct {
    uint32_t version;
    config_log_level_t log_level;
    wifi_config_data_t wifi;
    ai_config_data_t ai;
    ui_config_data_t ui;
    audio_config_data_t audio;
    led_config_data_t led;
} app_config_t;

const app_config_t *app_config_get_default(void);
esp_err_t app_config_validate(const app_config_t *config);

#ifdef __cplusplus
}
#endif
