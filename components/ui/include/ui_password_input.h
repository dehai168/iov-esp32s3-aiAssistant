#pragma once

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t ui_password_input_show(const char *ssid);
esp_err_t ui_password_input_set_value(const char *password);
const char *ui_password_input_get_value(void);

#ifdef __cplusplus
}
#endif
