#include "ui_password_input.h"

#include <string.h>

#include "esp_check.h"
#include "ui_manager.h"

static char s_password[65];
static char s_ssid[33];

esp_err_t ui_password_input_show(const char *ssid)
{
    ESP_RETURN_ON_FALSE(ssid != NULL, ESP_ERR_INVALID_ARG, "ui_password_input", "ssid is null");
    strncpy(s_ssid, ssid, sizeof(s_ssid) - 1U);
    s_ssid[sizeof(s_ssid) - 1U] = '\0';
    ui_clear(UI_COLOR_RGB565(244, 246, 255));
    ui_fill_rect(0, 0, LCD_WIDTH, 18, UI_COLOR_RGB565(96, 84, 196));
    ui_draw_text(8, 5, "ENTER PASSWORD", UI_COLOR_RGB565(255, 255, 255), UI_COLOR_RGB565(96, 84, 196), 1);
    ui_draw_text(10, 28, s_ssid, UI_COLOR_RGB565(32, 32, 32), UI_COLOR_RGB565(244, 246, 255), 1);
    ui_draw_rect(10, 48, 108, 18, UI_COLOR_RGB565(80, 90, 120));
    ui_draw_text(14, 53, s_password[0] != '\0' ? "********" : "EMPTY", UI_COLOR_RGB565(60, 70, 90), UI_COLOR_RGB565(244, 246, 255), 1);
    ui_draw_rect(10, 84, 46, 18, UI_COLOR_RGB565(46, 204, 113));
    ui_draw_rect(72, 84, 46, 18, UI_COLOR_RGB565(231, 76, 60));
    ui_draw_text(18, 89, "OK", UI_COLOR_RGB565(46, 204, 113), UI_COLOR_RGB565(244, 246, 255), 1);
    ui_draw_text(82, 89, "BACK", UI_COLOR_RGB565(231, 76, 60), UI_COLOR_RGB565(244, 246, 255), 1);
    return ui_present();
}

esp_err_t ui_password_input_set_value(const char *password)
{
    ESP_RETURN_ON_FALSE(password != NULL, ESP_ERR_INVALID_ARG, "ui_password_input", "password is null");
    strncpy(s_password, password, sizeof(s_password) - 1U);
    s_password[sizeof(s_password) - 1U] = '\0';
    return ui_password_input_show(s_ssid[0] != '\0' ? s_ssid : "WIFI");
}

const char *ui_password_input_get_value(void)
{
    return s_password;
}
