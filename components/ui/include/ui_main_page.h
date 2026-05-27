#pragma once

#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t ui_main_page_show(void);
esp_err_t ui_main_page_set_status(const char *status_text, uint8_t level_percent);

#ifdef __cplusplus
}
#endif
