#include "ui_manager.h"

#include <ctype.h>
#include <stddef.h>

#include "esp_check.h"
#include "esp_heap_caps.h"
#include "event_bus.h"
#include "event_types.h"

#define UI_MAX_PAGE_HANDLERS 8U

typedef struct {
    ui_page_id_t page_id;
    ui_page_render_fn_t handler;
} ui_page_entry_t;

static ui_page_entry_t s_pages[UI_MAX_PAGE_HANDLERS];
static ui_page_id_t s_current_page = UI_PAGE_NONE;
static uint16_t *s_framebuffer;

typedef struct {
    char ch;
    uint8_t rows[7];
} ui_glyph_t;

static const ui_glyph_t s_glyphs[] = {
    {' ', {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}},
    {'-', {0x00, 0x00, 0x00, 0x1F, 0x00, 0x00, 0x00}},
    {'.', {0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x0C}},
    {':', {0x00, 0x0C, 0x0C, 0x00, 0x0C, 0x0C, 0x00}},
    {'0', {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E}},
    {'1', {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E}},
    {'2', {0x0E, 0x11, 0x01, 0x06, 0x08, 0x10, 0x1F}},
    {'3', {0x1E, 0x01, 0x01, 0x0E, 0x01, 0x01, 0x1E}},
    {'4', {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02}},
    {'5', {0x1F, 0x10, 0x10, 0x1E, 0x01, 0x01, 0x1E}},
    {'6', {0x0E, 0x10, 0x10, 0x1E, 0x11, 0x11, 0x0E}},
    {'7', {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08}},
    {'8', {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E}},
    {'9', {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x01, 0x0E}},
    {'A', {0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}},
    {'B', {0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E}},
    {'C', {0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E}},
    {'D', {0x1E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1E}},
    {'E', {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F}},
    {'F', {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10}},
    {'G', {0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0E}},
    {'H', {0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}},
    {'I', {0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E}},
    {'J', {0x01, 0x01, 0x01, 0x01, 0x11, 0x11, 0x0E}},
    {'K', {0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11}},
    {'L', {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F}},
    {'M', {0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11}},
    {'N', {0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11}},
    {'O', {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}},
    {'P', {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10}},
    {'Q', {0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D}},
    {'R', {0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11}},
    {'S', {0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E}},
    {'T', {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04}},
    {'U', {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}},
    {'V', {0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04}},
    {'W', {0x11, 0x11, 0x11, 0x15, 0x15, 0x15, 0x0A}},
    {'X', {0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11}},
    {'Y', {0x11, 0x11, 0x0A, 0x04, 0x04, 0x04, 0x04}},
    {'Z', {0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F}},
};

static const ui_glyph_t *ui_find_glyph(char ch)
{
    char normalized = (char)toupper((unsigned char)ch);
    for (size_t i = 0; i < sizeof(s_glyphs) / sizeof(s_glyphs[0]); ++i) {
        if (s_glyphs[i].ch == normalized) {
            return &s_glyphs[i];
        }
    }
    return &s_glyphs[0];
}

esp_err_t ui_init(void)
{
    s_current_page = UI_PAGE_NONE;
    if (s_framebuffer == NULL) {
        s_framebuffer = heap_caps_calloc(LCD_WIDTH * LCD_HEIGHT, sizeof(uint16_t), MALLOC_CAP_DEFAULT);
        ESP_RETURN_ON_FALSE(s_framebuffer != NULL, ESP_ERR_NO_MEM, "ui_manager", "framebuffer alloc failed");
    }
    for (size_t i = 0; i < UI_MAX_PAGE_HANDLERS; ++i) {
        s_pages[i].page_id = UI_PAGE_NONE;
        s_pages[i].handler = NULL;
    }
    return ESP_OK;
}

esp_err_t ui_register_page(ui_page_id_t page_id, ui_page_render_fn_t handler)
{
    ESP_RETURN_ON_FALSE(handler != NULL, ESP_ERR_INVALID_ARG, "ui_manager", "handler is null");

    for (size_t i = 0; i < UI_MAX_PAGE_HANDLERS; ++i) {
        if ((s_pages[i].page_id == UI_PAGE_NONE) || (s_pages[i].page_id == page_id)) {
            s_pages[i].page_id = page_id;
            s_pages[i].handler = handler;
            return ESP_OK;
        }
    }

    return ESP_ERR_NO_MEM;
}

esp_err_t ui_switch_page(ui_page_id_t page_id)
{
    s_current_page = page_id;
    app_event_t event = {
        .id = APP_EVENT_UI_PAGE_CHANGED,
        .payload = &s_current_page,
        .payload_size = sizeof(s_current_page),
    };
    (void)event_bus_publish(&event, 0U);
    return ui_update_display();
}

esp_err_t ui_update_display(void)
{
    for (size_t i = 0; i < UI_MAX_PAGE_HANDLERS; ++i) {
        if ((s_pages[i].page_id == s_current_page) && (s_pages[i].handler != NULL)) {
            return s_pages[i].handler();
        }
    }
    return ESP_ERR_NOT_FOUND;
}

ui_page_id_t ui_get_current_page(void)
{
    return s_current_page;
}

uint16_t *ui_get_framebuffer(void)
{
    return s_framebuffer;
}

void ui_clear(uint16_t color)
{
    if (s_framebuffer == NULL) {
        return;
    }
    for (size_t i = 0; i < LCD_WIDTH * LCD_HEIGHT; ++i) {
        s_framebuffer[i] = color;
    }
}

void ui_fill_rect(uint16_t x, uint16_t y, uint16_t width, uint16_t height, uint16_t color)
{
    if (s_framebuffer == NULL) {
        return;
    }
    uint16_t x_end = (uint16_t)((x + width > LCD_WIDTH) ? LCD_WIDTH : (x + width));
    uint16_t y_end = (uint16_t)((y + height > LCD_HEIGHT) ? LCD_HEIGHT : (y + height));
    for (uint16_t row = y; row < y_end; ++row) {
        for (uint16_t col = x; col < x_end; ++col) {
            s_framebuffer[row * LCD_WIDTH + col] = color;
        }
    }
}

void ui_draw_hline(uint16_t x, uint16_t y, uint16_t width, uint16_t color)
{
    ui_fill_rect(x, y, width, 1U, color);
}

void ui_draw_vline(uint16_t x, uint16_t y, uint16_t height, uint16_t color)
{
    ui_fill_rect(x, y, 1U, height, color);
}

void ui_draw_rect(uint16_t x, uint16_t y, uint16_t width, uint16_t height, uint16_t color)
{
    if ((width == 0U) || (height == 0U)) {
        return;
    }
    ui_draw_hline(x, y, width, color);
    ui_draw_hline(x, (uint16_t)(y + height - 1U), width, color);
    ui_draw_vline(x, y, height, color);
    ui_draw_vline((uint16_t)(x + width - 1U), y, height, color);
}

void ui_draw_char(uint16_t x, uint16_t y, char ch, uint16_t color, uint16_t bg_color, uint8_t scale)
{
    const ui_glyph_t *glyph = ui_find_glyph(ch);
    if (scale == 0U) {
        scale = 1U;
    }
    for (uint8_t row = 0; row < 7U; ++row) {
        for (uint8_t col = 0; col < 5U; ++col) {
            bool on = ((glyph->rows[row] >> (4U - col)) & 0x01U) != 0U;
            ui_fill_rect((uint16_t)(x + col * scale),
                         (uint16_t)(y + row * scale),
                         scale,
                         scale,
                         on ? color : bg_color);
        }
    }
}

void ui_draw_text(uint16_t x, uint16_t y, const char *text, uint16_t color, uint16_t bg_color, uint8_t scale)
{
    uint16_t cursor_x = x;
    if (text == NULL) {
        return;
    }
    if (scale == 0U) {
        scale = 1U;
    }
    while (*text != '\0') {
        ui_draw_char(cursor_x, y, *text, color, bg_color, scale);
        cursor_x = (uint16_t)(cursor_x + 6U * scale);
        ++text;
    }
}

esp_err_t ui_present(void)
{
    ESP_RETURN_ON_FALSE(s_framebuffer != NULL, ESP_ERR_INVALID_STATE, "ui_manager", "framebuffer not ready");
    return lcd_write_frame(s_framebuffer, LCD_WIDTH * LCD_HEIGHT);
}
