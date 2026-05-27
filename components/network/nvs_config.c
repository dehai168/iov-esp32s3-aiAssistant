#include "nvs_config.h"

#include <stdbool.h>
#include <string.h>

#include "esp_check.h"
#include "nvs.h"
#include "nvs_flash.h"

static const char *TAG = "nvs_config";
static bool s_initialized;

esp_err_t nvs_config_init(void)
{
    esp_err_t err = nvs_flash_init();
    if ((err == ESP_ERR_NVS_NO_FREE_PAGES) || (err == ESP_ERR_NVS_NEW_VERSION_FOUND)) {
        ESP_RETURN_ON_ERROR(nvs_flash_erase(), TAG, "nvs erase failed");
        err = nvs_flash_init();
    }
    ESP_RETURN_ON_ERROR(err, TAG, "nvs flash init failed");
    s_initialized = true;
    return ESP_OK;
}

esp_err_t nvs_save_wifi_config(const char *ssid, const char *password)
{
    nvs_handle_t handle;
    esp_err_t ret = ESP_OK;
    ESP_RETURN_ON_FALSE(s_initialized, ESP_ERR_INVALID_STATE, "nvs_config", "nvs config not initialized");
    ESP_RETURN_ON_FALSE(ssid != NULL, ESP_ERR_INVALID_ARG, "nvs_config", "ssid is null");
    ESP_RETURN_ON_FALSE(password != NULL, ESP_ERR_INVALID_ARG, "nvs_config", "password is null");
    ESP_RETURN_ON_ERROR(nvs_open(WIFI_CONFIG_NAMESPACE, NVS_READWRITE, &handle), TAG, "nvs open failed");
    ESP_GOTO_ON_ERROR(nvs_set_str(handle, "ssid", ssid), exit, TAG, "save ssid failed");
    ESP_GOTO_ON_ERROR(nvs_set_str(handle, "password", password), exit, TAG, "save password failed");
    ESP_GOTO_ON_ERROR(nvs_set_u8(handle, "autoconnect", 1U), exit, TAG, "save autoconnect failed");
    ESP_GOTO_ON_ERROR(nvs_commit(handle), exit, TAG, "nvs commit failed");
exit:
    nvs_close(handle);
    return ret;
}

esp_err_t nvs_load_wifi_config(wifi_config_data_t *wifi_config)
{
    nvs_handle_t handle;
    size_t ssid_len = sizeof(wifi_config->ssid);
    size_t password_len = sizeof(wifi_config->password);
    uint8_t auto_connect = 1U;

    ESP_RETURN_ON_FALSE(s_initialized, ESP_ERR_INVALID_STATE, "nvs_config", "nvs config not initialized");
    ESP_RETURN_ON_FALSE(wifi_config != NULL, ESP_ERR_INVALID_ARG, "nvs_config", "wifi config is null");
    memset(wifi_config, 0, sizeof(*wifi_config));

    esp_err_t ret = nvs_open(WIFI_CONFIG_NAMESPACE, NVS_READONLY, &handle);
    if (ret == ESP_ERR_NVS_NOT_FOUND) {
        wifi_config->auto_connect = true;
        return ESP_ERR_NOT_FOUND;
    }
    ESP_RETURN_ON_ERROR(ret, TAG, "nvs open failed");

    ret = nvs_get_str(handle, "ssid", wifi_config->ssid, &ssid_len);
    if (ret == ESP_ERR_NVS_NOT_FOUND) {
        nvs_close(handle);
        wifi_config->auto_connect = true;
        return ESP_ERR_NOT_FOUND;
    }
    ESP_GOTO_ON_ERROR(ret, exit, TAG, "load ssid failed");
    ESP_GOTO_ON_ERROR(nvs_get_str(handle, "password", wifi_config->password, &password_len), exit, TAG, "load password failed");
    ret = nvs_get_u8(handle, "autoconnect", &auto_connect);
    if (ret == ESP_ERR_NVS_NOT_FOUND) {
        auto_connect = 1U;
        ret = ESP_OK;
    }
    ESP_GOTO_ON_ERROR(ret, exit, TAG, "load autoconnect failed");
    wifi_config->auto_connect = (auto_connect != 0U);

exit:
    nvs_close(handle);
    return ret;
}

esp_err_t nvs_clear_wifi_config(void)
{
    nvs_handle_t handle;
    ESP_RETURN_ON_FALSE(s_initialized, ESP_ERR_INVALID_STATE, "nvs_config", "nvs config not initialized");
    ESP_RETURN_ON_ERROR(nvs_open(WIFI_CONFIG_NAMESPACE, NVS_READWRITE, &handle), TAG, "nvs open failed");
    esp_err_t ret = nvs_erase_all(handle);
    if (ret == ESP_OK) {
        ret = nvs_commit(handle);
    }
    nvs_close(handle);
    return ret;
}

esp_err_t nvs_set_config_blob(const char *key, const void *value, size_t size)
{
    nvs_handle_t handle;
    ESP_RETURN_ON_FALSE(s_initialized, ESP_ERR_INVALID_STATE, "nvs_config", "nvs config not initialized");
    ESP_RETURN_ON_FALSE(key != NULL, ESP_ERR_INVALID_ARG, "nvs_config", "key is null");
    ESP_RETURN_ON_FALSE(value != NULL, ESP_ERR_INVALID_ARG, "nvs_config", "value is null");
    ESP_RETURN_ON_ERROR(nvs_open(APP_CONFIG_NAMESPACE, NVS_READWRITE, &handle), TAG, "nvs open failed");
    esp_err_t ret = nvs_set_blob(handle, key, value, size);
    if (ret == ESP_OK) {
        ret = nvs_commit(handle);
    }
    nvs_close(handle);
    return ret;
}

esp_err_t nvs_get_config_blob(const char *key, void *value, size_t size)
{
    nvs_handle_t handle;
    size_t required_size = size;
    ESP_RETURN_ON_FALSE(s_initialized, ESP_ERR_INVALID_STATE, "nvs_config", "nvs config not initialized");
    ESP_RETURN_ON_FALSE(key != NULL, ESP_ERR_INVALID_ARG, "nvs_config", "key is null");
    ESP_RETURN_ON_FALSE(value != NULL, ESP_ERR_INVALID_ARG, "nvs_config", "value is null");
    ESP_RETURN_ON_ERROR(nvs_open(APP_CONFIG_NAMESPACE, NVS_READONLY, &handle), TAG, "nvs open failed");
    esp_err_t ret = nvs_get_blob(handle, key, value, &required_size);
    nvs_close(handle);
    return ret;
}
