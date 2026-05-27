#include "ui_avatar.h"

#include <string.h>

#include "esp_check.h"
#include "esp_log.h"
#include "ui_manager.h"

extern const uint16_t g_avatar_rgb565_width;
extern const uint16_t g_avatar_rgb565_height;
extern const uint16_t g_avatar_rgb565[];

static const char *TAG = "ui_avatar";
static bool s_initialized;

static void ui_avatar_draw_fallback(void)
{
    const uint16_t bg = UI_COLOR_RGB565(253U, 246U, 229U);
    const uint16_t face = UI_COLOR_RGB565(255U, 214U, 153U);
    const uint16_t hair = UI_COLOR_RGB565(39U, 53U, 76U);
    const uint16_t accent = UI_COLOR_RGB565(232U, 93U, 76U);

    ui_clear(bg);
    ui_fill_rect(0, 0, LCD_WIDTH, 14, accent);
    ui_fill_rect(20, 24, 88, 88, face);
    ui_fill_rect(20, 24, 88, 22, hair);
    ui_fill_rect(44, 58, 8, 8, UI_COLOR_RGB565(30, 30, 30));
    ui_fill_rect(76, 58, 8, 8, UI_COLOR_RGB565(30, 30, 30));
    ui_fill_rect(54, 88, 20, 6, accent);
}

static void ui_avatar_blit_embedded(void)
{
    uint16_t *framebuffer = ui_get_framebuffer();
    uint16_t width = g_avatar_rgb565_width;
    uint16_t height = g_avatar_rgb565_height;

    if ((framebuffer == NULL) || (width == 0U) || (height == 0U) || (width > LCD_WIDTH) || (height > LCD_HEIGHT)) {
        ui_avatar_draw_fallback();
        return;
    }

    ui_clear(0x0000U);
    for (uint16_t y = 0; y < height; ++y) {
        memcpy(&framebuffer[y * LCD_WIDTH],
               &g_avatar_rgb565[y * width],
               (size_t)width * sizeof(uint16_t));
    }
}

esp_err_t ui_avatar_init(void)
{
    s_initialized = true;
    ESP_LOGI(TAG, "avatar ready (%ux%u embedded from %s)", (unsigned)g_avatar_rgb565_width, (unsigned)g_avatar_rgb565_height, UI_AVATAR_URL);
    return ESP_OK;
}

esp_err_t ui_avatar_show(void)
{
    ESP_RETURN_ON_FALSE(s_initialized, ESP_ERR_INVALID_STATE, TAG, "avatar not initialized");
    ui_avatar_blit_embedded();
    return ui_present();
}

esp_err_t ui_avatar_refresh_from_url(void)
{
    /* Runtime PNG decode is not enabled yet; rebuild avatar_image_rgb565.c via tools/gen_avatar_rgb565.py */
    return ui_avatar_show();
}
