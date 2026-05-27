#pragma once

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

#define PROVISIONING_AP_SSID "ESP32S3-SETUP"
#define PROVISIONING_AP_PASSWORD ""

esp_err_t provisioning_server_start(void);
esp_err_t provisioning_server_stop(void);

#ifdef __cplusplus
}
#endif
