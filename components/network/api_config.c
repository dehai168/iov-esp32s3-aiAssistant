#include "api_config.h"

#include <stdbool.h>
#include <string.h>

#include "esp_check.h"

static ai_config_data_t s_ai_config;
static bool s_initialized;

static void api_config_load_defaults(void)
{
    if (!s_initialized) {
        s_ai_config = app_config_get_default()->ai;
        s_initialized = true;
    }
}

const ai_config_data_t *api_config_get(void)
{
    api_config_load_defaults();
    return &s_ai_config;
}

esp_err_t api_config_set(const ai_config_data_t *config)
{
    ESP_RETURN_ON_FALSE(config != NULL, ESP_ERR_INVALID_ARG, "api_config", "config is null");
    ESP_RETURN_ON_FALSE(strlen(config->endpoint) <= APP_MAX_API_ENDPOINT_LEN, ESP_ERR_INVALID_SIZE, "api_config", "endpoint too long");
    ESP_RETURN_ON_FALSE(strlen(config->api_key) <= APP_MAX_API_KEY_LEN, ESP_ERR_INVALID_SIZE, "api_config", "api key too long");
    ESP_RETURN_ON_FALSE(strlen(config->app_id) <= APP_MAX_API_APP_ID_LEN, ESP_ERR_INVALID_SIZE, "api_config", "app id too long");
    ESP_RETURN_ON_FALSE(strlen(config->resource_id) <= APP_MAX_API_RESOURCE_ID_LEN, ESP_ERR_INVALID_SIZE, "api_config", "resource id too long");
    ESP_RETURN_ON_FALSE(strlen(config->app_key) <= APP_MAX_API_APP_KEY_LEN, ESP_ERR_INVALID_SIZE, "api_config", "app key too long");
    ESP_RETURN_ON_FALSE(strlen(config->connect_id) <= APP_MAX_API_CONNECT_ID_LEN, ESP_ERR_INVALID_SIZE, "api_config", "connect id too long");
    ESP_RETURN_ON_FALSE(strlen(config->model) <= APP_MAX_MODEL_NAME_LEN, ESP_ERR_INVALID_SIZE, "api_config", "model too long");
    s_ai_config = *config;
    s_initialized = true;
    return ESP_OK;
}
