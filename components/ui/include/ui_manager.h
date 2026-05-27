#pragma once

#include <stdint.h>

#include "esp_err.h"
#include "lcd_driver.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    UI_PAGE_NONE = 0,
    UI_PAGE_QR_CONFIG,
    UI_PAGE_WIFI_SELECT,
    UI_PAGE_WIFI_PASSWORD,
    UI_PAGE_WIFI_STATUS,
    UI_PAGE_MAIN,
} ui_page_id_t;

typedef esp_err_t (*ui_page_render_fn_t)(void);

#define UI_COLOR_RGB565(r, g, b) (uint16_t)((((r) & 0xF8U) << 8) | (((g) & 0xFCU) << 3) | (((b) & 0xF8U) >> 3))

esp_err_t ui_init(void);
esp_err_t ui_register_page(ui_page_id_t page_id, ui_page_render_fn_t handler);
esp_err_t ui_switch_page(ui_page_id_t page_id);
esp_err_t ui_update_display(void);
ui_page_id_t ui_get_current_page(void);
uint16_t *ui_get_framebuffer(void);
void ui_clear(uint16_t color);
void ui_fill_rect(uint16_t x, uint16_t y, uint16_t width, uint16_t height, uint16_t color);
void ui_draw_rect(uint16_t x, uint16_t y, uint16_t width, uint16_t height, uint16_t color);
void ui_draw_hline(uint16_t x, uint16_t y, uint16_t width, uint16_t color);
void ui_draw_vline(uint16_t x, uint16_t y, uint16_t height, uint16_t color);
void ui_draw_char(uint16_t x, uint16_t y, char ch, uint16_t color, uint16_t bg_color, uint8_t scale);
void ui_draw_text(uint16_t x, uint16_t y, const char *text, uint16_t color, uint16_t bg_color, uint8_t scale);
esp_err_t ui_present(void);

#ifdef __cplusplus
}
#endif
