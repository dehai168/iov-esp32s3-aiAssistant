#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

#define LCD_WIDTH 128U
#define LCD_HEIGHT 128U

typedef struct {
    uint16_t width;
    uint16_t height;
    uint8_t brightness;
    bool initialized;
} lcd_state_t;

esp_err_t lcd_init(void);
esp_err_t lcd_fill_color(uint16_t rgb565);
esp_err_t lcd_write_frame(const uint16_t *buffer, size_t pixel_count);
esp_err_t lcd_set_brightness(uint8_t level);
const lcd_state_t *lcd_get_state(void);

#ifdef __cplusplus
}
#endif
