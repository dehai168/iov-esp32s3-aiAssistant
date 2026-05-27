#include "config.h"

#include <string.h>

#include "config_user.h"
#include "esp_check.h"

static const app_config_t s_default_config = {
    .version = APP_CONFIG_VERSION,
    .log_level = CONFIG_LOG_LEVEL_INFO,
    .wifi = {
        .ssid = "",
        .password = "",
        .auto_connect = true,
    },
    .ai = {
        .endpoint = APP_AI_ENDPOINT,
        .api_key = APP_AI_ACCESS_KEY,
        .app_id = APP_AI_APP_ID,
        .resource_id = APP_AI_RESOURCE_ID,
        .app_key = APP_AI_APP_KEY,
        .connect_id = APP_AI_CONNECT_ID,
        .model = APP_AI_MODEL,
        .timeout_ms = APP_AI_TIMEOUT_MS,
    },
    .ui = {
        .brightness = 80U,
        .font_scale = 1U,
        .animation_fps = 24U,
    },
    .audio = {
        .sample_rate_hz = 16000U,
        .mic_gain = 78U,
        .speaker_volume = 92U,
    },
    .led = {
        .red = 0U,
        .green = 255U,
        .blue = 0U,
        .effect_period_ms = 1200U,
    },
};

const app_config_t *app_config_get_default(void)
{
    return &s_default_config;
}

esp_err_t app_config_validate(const app_config_t *config)
{
    ESP_RETURN_ON_FALSE(config != NULL, ESP_ERR_INVALID_ARG, "config", "config is null");
    ESP_RETURN_ON_FALSE(config->version == APP_CONFIG_VERSION, ESP_ERR_INVALID_VERSION, "config", "version mismatch");
    ESP_RETURN_ON_FALSE(config->ui.brightness <= 100U, ESP_ERR_INVALID_ARG, "config", "brightness out of range");
    ESP_RETURN_ON_FALSE(config->ui.font_scale > 0U, ESP_ERR_INVALID_ARG, "config", "font scale must be positive");
    ESP_RETURN_ON_FALSE(config->ui.animation_fps > 0U, ESP_ERR_INVALID_ARG, "config", "animation fps must be positive");
    ESP_RETURN_ON_FALSE(config->audio.sample_rate_hz >= 8000U, ESP_ERR_INVALID_ARG, "config", "sample rate too low");
    ESP_RETURN_ON_FALSE(config->audio.mic_gain <= 100U, ESP_ERR_INVALID_ARG, "config", "mic gain out of range");
    ESP_RETURN_ON_FALSE(config->audio.speaker_volume <= 100U, ESP_ERR_INVALID_ARG, "config", "speaker volume out of range");
    ESP_RETURN_ON_FALSE(config->led.effect_period_ms >= 100U, ESP_ERR_INVALID_ARG, "config", "led period too small");
    ESP_RETURN_ON_FALSE(strlen(config->wifi.ssid) <= APP_MAX_SSID_LEN, ESP_ERR_INVALID_SIZE, "config", "ssid too long");
    ESP_RETURN_ON_FALSE(strlen(config->wifi.password) <= APP_MAX_WIFI_PASSWORD_LEN, ESP_ERR_INVALID_SIZE, "config", "password too long");
    ESP_RETURN_ON_FALSE(strlen(config->ai.endpoint) <= APP_MAX_API_ENDPOINT_LEN, ESP_ERR_INVALID_SIZE, "config", "endpoint too long");
    ESP_RETURN_ON_FALSE(strlen(config->ai.api_key) <= APP_MAX_API_KEY_LEN, ESP_ERR_INVALID_SIZE, "config", "api key too long");
    ESP_RETURN_ON_FALSE(strlen(config->ai.app_id) <= APP_MAX_API_APP_ID_LEN, ESP_ERR_INVALID_SIZE, "config", "app id too long");
    ESP_RETURN_ON_FALSE(strlen(config->ai.resource_id) <= APP_MAX_API_RESOURCE_ID_LEN, ESP_ERR_INVALID_SIZE, "config", "resource id too long");
    ESP_RETURN_ON_FALSE(strlen(config->ai.app_key) <= APP_MAX_API_APP_KEY_LEN, ESP_ERR_INVALID_SIZE, "config", "app key too long");
    ESP_RETURN_ON_FALSE(strlen(config->ai.connect_id) <= APP_MAX_API_CONNECT_ID_LEN, ESP_ERR_INVALID_SIZE, "config", "connect id too long");
    ESP_RETURN_ON_FALSE(strlen(config->ai.model) <= APP_MAX_MODEL_NAME_LEN, ESP_ERR_INVALID_SIZE, "config", "model name too long");

    return ESP_OK;
}
