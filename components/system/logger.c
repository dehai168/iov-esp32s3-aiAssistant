#include "logger.h"

#include "config.h"
#include "esp_log.h"

static const char *TAG = "logger";

static esp_log_level_t resolve_log_level(config_log_level_t level)
{
    switch (level) {
    case CONFIG_LOG_LEVEL_ERROR:
        return ESP_LOG_ERROR;
    case CONFIG_LOG_LEVEL_WARN:
        return ESP_LOG_WARN;
    case CONFIG_LOG_LEVEL_INFO:
        return ESP_LOG_INFO;
    case CONFIG_LOG_LEVEL_DEBUG:
        return ESP_LOG_DEBUG;
    default:
        return ESP_LOG_INFO;
    }
}

esp_err_t logger_init(void)
{
    const app_config_t *config = app_config_get_default();
    esp_log_level_set("*", resolve_log_level(config->log_level));
    ESP_LOGI(TAG, "logger initialized");
    return ESP_OK;
}
