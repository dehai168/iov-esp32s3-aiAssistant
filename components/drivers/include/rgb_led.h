#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    RGB_LED_MODE_OFF = 0,
    RGB_LED_MODE_SOLID,
    RGB_LED_MODE_BLINK,
    RGB_LED_MODE_BREATHING,
} rgb_led_mode_t;

typedef struct {
    uint8_t red;
    uint8_t green;
    uint8_t blue;
    rgb_led_mode_t mode;
    uint32_t interval_ms;
} rgb_led_state_t;

esp_err_t rgb_led_init(void);
esp_err_t rgb_set_color(uint8_t red, uint8_t green, uint8_t blue);
esp_err_t rgb_blink(uint32_t interval_ms, uint8_t count);
esp_err_t rgb_breathing(uint32_t period_ms);
esp_err_t rgb_off(void);
esp_err_t rgb_tick(void);
const rgb_led_state_t *rgb_get_state(void);

#ifdef __cplusplus
}
#endif
