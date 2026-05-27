#pragma once

#include <stddef.h>

#include "config.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t nvs_config_init(void);
esp_err_t nvs_save_wifi_config(const char *ssid, const char *password);
esp_err_t nvs_load_wifi_config(wifi_config_data_t *wifi_config);
esp_err_t nvs_clear_wifi_config(void);
esp_err_t nvs_set_config_blob(const char *key, const void *value, size_t size);
esp_err_t nvs_get_config_blob(const char *key, void *value, size_t size);

#ifdef __cplusplus
}
#endif
