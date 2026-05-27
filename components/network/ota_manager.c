#include "ota_manager.h"

#include "esp_check.h"

esp_err_t ota_check_update(void)
{
    return ESP_OK;
}

esp_err_t ota_download_and_install(const char *url)
{
    ESP_RETURN_ON_FALSE(url != NULL, ESP_ERR_INVALID_ARG, "ota_manager", "url is null");
    return ESP_ERR_NOT_SUPPORTED;
}

esp_err_t ota_rollback(void)
{
    return ESP_OK;
}
