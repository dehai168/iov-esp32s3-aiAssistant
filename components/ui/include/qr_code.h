#pragma once

#include <stddef.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t qr_generate_wifi_config(const char *ssid, const char *ip_address, char *output, size_t output_size);
esp_err_t qr_display_on_screen(const char *qr_payload);
esp_err_t qr_clear(void);

#ifdef __cplusplus
}
#endif
