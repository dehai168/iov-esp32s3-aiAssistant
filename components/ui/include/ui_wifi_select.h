#pragma once

#include <stddef.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t ui_wifi_select_show(void);
esp_err_t ui_wifi_select_set_index(size_t index);

#ifdef __cplusplus
}
#endif
