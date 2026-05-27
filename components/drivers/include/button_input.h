#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    APP_BUTTON_VOLUME_DOWN = 0,
    APP_BUTTON_SLEEP_WAKE = 1,
    APP_BUTTON_VOLUME_UP = 2,
    APP_BUTTON_COUNT = 3,
} app_button_id_t;

esp_err_t button_input_init(void);
esp_err_t button_input_poll(void);

#ifdef __cplusplus
}
#endif
