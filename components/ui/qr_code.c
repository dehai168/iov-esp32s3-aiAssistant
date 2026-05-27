#include "qr_code.h"

#include <stdio.h>
#include <string.h>

#include "esp_check.h"
#include "esp_log.h"
#include "qr_generator.h"
#include "ui_manager.h"
#include "wifi_manager.h"

static const char *TAG = "qr_code";
static qr_code_t qr_code;

esp_err_t qr_generate_wifi_config(const char *ssid, const char *ip_address, char *output, size_t output_size)
{
    (void)ssid;
    ESP_RETURN_ON_FALSE(ip_address != NULL, ESP_ERR_INVALID_ARG, "qr_code", "ip address is null");
    ESP_RETURN_ON_FALSE(output != NULL, ESP_ERR_INVALID_ARG, "qr_code", "output is null");

    int written = snprintf(output, output_size, "http://%s/", ip_address);
    ESP_RETURN_ON_FALSE((written > 0) && ((size_t)written < output_size), ESP_ERR_INVALID_SIZE, "qr_code", "qr output truncated");
    return ESP_OK;
}

esp_err_t qr_display_on_screen(const char *qr_payload)
{
    ESP_RETURN_ON_FALSE(qr_payload != NULL, ESP_ERR_INVALID_ARG, "qr_code", "qr payload is null");

    if (qr_generate(&qr_code, (const uint8_t *)qr_payload, strlen(qr_payload)) != 0) {
        ESP_LOGE(TAG, "Failed to generate QR code for: %s", qr_payload);
        return ESP_FAIL;
    }

    const uint16_t qr_size = (uint16_t)qr_code.size;
    uint16_t module_size = 4U;
    uint16_t quiet_zone = 2U;

    if ((qr_size + (quiet_zone * 2U)) * module_size > (LCD_WIDTH - 8U)) {
        module_size = 3U;
    }
    if ((qr_size + (quiet_zone * 2U)) * module_size > (LCD_WIDTH - 8U)) {
        module_size = 2U;
    }

    const uint16_t qr_display_size = (uint16_t)(qr_size * module_size);
    const uint16_t frame_size = (uint16_t)(qr_display_size + (quiet_zone * 2U * module_size));
    const uint16_t start_x = (uint16_t)((LCD_WIDTH - frame_size) / 2U);
    const uint16_t start_y = (uint16_t)((LCD_HEIGHT - frame_size - 20U) / 2U);

    ui_clear(UI_COLOR_RGB565(255, 255, 255));
    ui_fill_rect(0, 0, LCD_WIDTH, 16, UI_COLOR_RGB565(196, 60, 60));
    ui_draw_text(16, 4, "WIFI SETUP", UI_COLOR_RGB565(255, 255, 255), UI_COLOR_RGB565(196, 60, 60), 1);

    ui_fill_rect(start_x, start_y, frame_size, frame_size, UI_COLOR_RGB565(255, 255, 255));
    ui_draw_rect((uint16_t)(start_x - 1U),
                 (uint16_t)(start_y - 1U),
                 (uint16_t)(frame_size + 2U),
                 (uint16_t)(frame_size + 2U),
                 UI_COLOR_RGB565(0, 0, 0));

    const uint16_t qr_origin_x = (uint16_t)(start_x + quiet_zone * module_size);
    const uint16_t qr_origin_y = (uint16_t)(start_y + quiet_zone * module_size);

    for (uint16_t row = 0; row < qr_size; ++row) {
        for (uint16_t col = 0; col < qr_size; ++col) {
            if (qr_get_module(&qr_code, row, col)) {
                ui_fill_rect((uint16_t)(qr_origin_x + col * module_size),
                             (uint16_t)(qr_origin_y + row * module_size),
                             module_size,
                             module_size,
                             UI_COLOR_RGB565(0, 0, 0));
            }
        }
    }

    ui_draw_text(4, (uint16_t)(LCD_HEIGHT - 12U), "Connect AP then scan", UI_COLOR_RGB565(40, 40, 40), UI_COLOR_RGB565(255, 255, 255), 1);

    ESP_LOGI(TAG, "QR displayed (%ux%u modules, %u px/module): %s", (unsigned)qr_size, (unsigned)qr_size, (unsigned)module_size, qr_payload);
    return ui_present();
}

esp_err_t qr_clear(void)
{
    ui_clear(UI_COLOR_RGB565(0, 0, 0));
    return ui_present();
}
