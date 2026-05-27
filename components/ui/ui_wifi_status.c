#include "ui_wifi_status.h"

#include <string.h>

#include "esp_check.h"
#include "ui_manager.h"

esp_err_t ui_wifi_status_show(const char *status_text)
{
    ESP_RETURN_ON_FALSE(status_text != NULL, ESP_ERR_INVALID_ARG, "ui_wifi_status", "status text is null");
    uint16_t accent = UI_COLOR_RGB565(40, 120, 230);
    if ((strstr(status_text, "Fail") != NULL) || (strstr(status_text, "Error") != NULL)) {
        accent = UI_COLOR_RGB565(210, 70, 50);
    } else if (strstr(status_text, "Connected") != NULL) {
        accent = UI_COLOR_RGB565(30, 160, 90);
    }

    ui_clear(UI_COLOR_RGB565(228, 240, 248));
    ui_fill_rect(0, 0, LCD_WIDTH, 24, accent);
    ui_draw_text(8, 8, "WIFI STATUS", UI_COLOR_RGB565(255, 255, 255), accent, 1);
    ui_fill_rect(18, 38, 92, 52, UI_COLOR_RGB565(255, 255, 255));
    ui_draw_rect(18, 38, 92, 52, UI_COLOR_RGB565(30, 30, 30));
    ui_draw_text(28, 42, status_text, UI_COLOR_RGB565(24, 36, 48), UI_COLOR_RGB565(255, 255, 255), 1);
    ui_fill_rect(28, 56, 72, 6, UI_COLOR_RGB565(210, 216, 224));
    ui_fill_rect(28, 56, 36, 6, accent);
    ui_draw_rect(28, 72, 72, 10, UI_COLOR_RGB565(80, 100, 120));
    ui_fill_rect(102, 74, 6, 6, accent);
    ui_draw_text(32, 92, "SIGNAL", UI_COLOR_RGB565(70, 80, 90), UI_COLOR_RGB565(228, 240, 248), 1);
    return ui_present();
}
