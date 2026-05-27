#pragma once

#include <stddef.h>
#include <stdbool.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

bool board_pins_ready(const int *pins, size_t pin_count);
esp_err_t board_require_pins(const char *tag, const int *pins, size_t pin_count);

#ifdef __cplusplus
}
#endif
