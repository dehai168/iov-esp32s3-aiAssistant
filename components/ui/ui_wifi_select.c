#include "ui_wifi_select.h"

#include "ui_manager.h"

static size_t s_selected_index;

esp_err_t ui_wifi_select_show(void)
{
    static const uint16_t row_colors[3] = {
        UI_COLOR_RGB565(255, 255, 255),
        UI_COLOR_RGB565(255, 247, 227),
        UI_COLOR_RGB565(239, 248, 255),
    };

    ui_clear(UI_COLOR_RGB565(235, 242, 248));
    ui_fill_rect(0, 0, LCD_WIDTH, 18, UI_COLOR_RGB565(58, 97, 140));
    ui_draw_text(8, 5, "SELECT WIFI", UI_COLOR_RGB565(255, 255, 255), UI_COLOR_RGB565(58, 97, 140), 1);
    for (uint16_t i = 0; i < 3U; ++i) {
        uint16_t y = (uint16_t)(24U + i * 28U);
        ui_fill_rect(12, y, 104, 20, row_colors[i]);
        ui_draw_rect(12, y, 104, 20, UI_COLOR_RGB565(70, 80, 90));
    }
    ui_fill_rect(16, (uint16_t)(28U + (s_selected_index % 3U) * 28U), 6, 12, UI_COLOR_RGB565(46, 204, 113));
    ui_draw_text(28, 30, "HOME WIFI", UI_COLOR_RGB565(30, 30, 30), row_colors[0], 1);
    ui_draw_text(28, 58, "OFFICE AP", UI_COLOR_RGB565(30, 30, 30), row_colors[1], 1);
    ui_draw_text(28, 86, "GUEST NET", UI_COLOR_RGB565(30, 30, 30), row_colors[2], 1);
    return ui_present();
}

esp_err_t ui_wifi_select_set_index(size_t index)
{
    s_selected_index = index;
    (void)s_selected_index;
    return ESP_OK;
}
