#include "ui_main_page.h"

#include <string.h>

#include "esp_check.h"
#include "gif_player.h"
#include "ui_manager.h"

static char s_status_text[32];
static uint8_t s_level_percent;

esp_err_t ui_main_page_show(void)
{
    const gif_player_state_t *gif_state = gif_get_state();
    uint16_t warm_bg = UI_COLOR_RGB565(253, 246, 229);
    uint16_t accent = UI_COLOR_RGB565(41, 121, 255);
    uint16_t face = UI_COLOR_RGB565(255, 214, 153);
    uint16_t hair = UI_COLOR_RGB565(39, 53, 76);
    uint16_t meter = UI_COLOR_RGB565(58, 176, 101);
    uint16_t pulse = UI_COLOR_RGB565(236, 98, 76);
    uint16_t anim_band = UI_COLOR_RGB565(113, 201, 206);
    uint16_t eye_shift = 0U;
    uint16_t mouth_y = 80U;
    bool resource_ready = (gif_state != NULL) && gif_state->file_present;

    if ((gif_state != NULL) && gif_state->loaded && (gif_state->frame_count > 0U)) {
        eye_shift = (uint16_t)(gif_state->current_frame % 3U);
        mouth_y = (uint16_t)(80U + (gif_state->current_frame % 4U));
        if (!resource_ready) {
            pulse = UI_COLOR_RGB565(240, 160, 82);
        } else if ((gif_state->current_frame % 2U) != 0U) {
            anim_band = UI_COLOR_RGB565(79, 140, 255);
        }
    }

    ui_clear(warm_bg);
    ui_fill_rect(0, 0, LCD_WIDTH, 20, pulse);
    ui_draw_text(10, 6, "AI ASSISTANT", UI_COLOR_RGB565(255, 255, 255), pulse, 1);
    ui_fill_rect(8, 24, 112, 96, UI_COLOR_RGB565(255, 255, 255));
    ui_draw_rect(8, 24, 112, 96, UI_COLOR_RGB565(45, 45, 45));
    ui_fill_rect(14, 30, 100, 6, anim_band);

    ui_fill_rect(34, 38, 60, 60, face);
    ui_fill_rect(34, 38, 60, 14, hair);
    ui_fill_rect((uint16_t)(48 + eye_shift), 60, 6, 6, UI_COLOR_RGB565(30, 30, 30));
    ui_fill_rect((uint16_t)(74 - eye_shift), 60, 6, 6, UI_COLOR_RGB565(30, 30, 30));
    ui_fill_rect(54, mouth_y, 20, 4, accent);

    ui_draw_rect(18, 106, 92, 8, UI_COLOR_RGB565(120, 120, 120));
    ui_fill_rect(20, 108, (uint16_t)((88U * s_level_percent) / 100U), 4, meter);
    ui_draw_text(18, 26, s_status_text[0] != '\0' ? s_status_text : "READY", UI_COLOR_RGB565(50, 60, 70), UI_COLOR_RGB565(255, 255, 255), 1);
    ui_draw_text(18, 116, "LEVEL", UI_COLOR_RGB565(70, 80, 90), warm_bg, 1);
    ui_draw_text(64, 116, resource_ready ? "GIF" : "ALT", UI_COLOR_RGB565(70, 80, 90), warm_bg, 1);
    return ui_present();
}

esp_err_t ui_main_page_set_status(const char *status_text, uint8_t level_percent)
{
    ESP_RETURN_ON_FALSE(status_text != NULL, ESP_ERR_INVALID_ARG, "ui_main_page", "status text is null");
    strncpy(s_status_text, status_text, sizeof(s_status_text) - 1U);
    s_status_text[sizeof(s_status_text) - 1U] = '\0';
    s_level_percent = level_percent;
    return ui_main_page_show();
}
