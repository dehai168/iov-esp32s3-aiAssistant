#include "qr_code.h"

#include <stdio.h>
#include <string.h>

#include "esp_check.h"
#include "qr_generator.h"
#include "ui_manager.h"
#include "wifi_manager.h"

// QR 码缓冲区
static qr_code_t qr_code;

esp_err_t qr_generate_wifi_config(const char *ssid, const char *ip_address, char *output, size_t output_size)
{
    ESP_RETURN_ON_FALSE(ssid != NULL, ESP_ERR_INVALID_ARG, "qr_code", "ssid is null");
    ESP_RETURN_ON_FALSE(ip_address != NULL, ESP_ERR_INVALID_ARG, "qr_code", "ip address is null");
    ESP_RETURN_ON_FALSE(output != NULL, ESP_ERR_INVALID_ARG, "qr_code", "output is null");

    int written = snprintf(output, output_size, "AP:%s URL:http://%s", ssid, ip_address);
    ESP_RETURN_ON_FALSE((written > 0) && ((size_t)written < output_size), ESP_ERR_INVALID_SIZE, "qr_code", "qr output truncated");
    return ESP_OK;
}

esp_err_t qr_display_on_screen(const char *qr_payload)
{
    ESP_RETURN_ON_FALSE(qr_payload != NULL, ESP_ERR_INVALID_ARG, "qr_code", "qr payload is null");
    
    // 生成 QR 码
    int err = qr_generate(&qr_code, (const uint8_t *)qr_payload, strlen(qr_payload));
    if (err != 0) {
        ESP_LOGE("qr_code", "Failed to generate QR code, error: %d", err);
        return ESP_FAIL;
    }
    
    // 屏幕配置
    ui_clear(UI_COLOR_RGB565(244, 237, 220));
    ui_fill_rect(0, 0, LCD_WIDTH, 18, UI_COLOR_RGB565(196, 60, 60));
    ui_fill_rect(0, 110, LCD_WIDTH, 18, UI_COLOR_RGB565(196, 60, 60));
    ui_draw_text(8, 5, "WIFI SETUP", UI_COLOR_RGB565(255, 255, 255), UI_COLOR_RGB565(196, 60, 60), 1);
    
    // 计算 QR 码的模块大小和起始位置
    uint16_t qr_size = qr_code.size;         // QR 码的实际大小
    uint16_t module_size = 4;                 // 每个模块 4 像素
    uint16_t qr_display_size = qr_size * module_size;
    uint16_t start_x = (LCD_WIDTH - qr_display_size) / 2;
    uint16_t start_y = 20;
    
    // 绘制白色背景
    ui_fill_rect((uint16_t)(start_x - 2), (uint16_t)(start_y - 2), 
                 (uint16_t)(qr_display_size + 4), (uint16_t)(qr_display_size + 4), 
                 UI_COLOR_RGB565(255, 255, 255));
    ui_draw_rect((uint16_t)(start_x - 4), (uint16_t)(start_y - 4), 
                 (uint16_t)(qr_display_size + 8), (uint16_t)(qr_display_size + 8), 
                 UI_COLOR_RGB565(40, 40, 40));
    
    // 绘制 QR 码数据 - 遍历每个模块
    for (uint16_t row = 0; row < qr_size; row++) {
        for (uint16_t col = 0; col < qr_size; col++) {
            // 检查该位置是否应该绘制黑色
            if (qr_get_module(&qr_code, row, col)) {
                ui_fill_rect((uint16_t)(start_x + col * module_size),
                             (uint16_t)(start_y + row * module_size),
                             module_size,
                             module_size,
                             UI_COLOR_RGB565(16, 16, 16));
            }
        }
    }
    
    // 显示 SSID 和 IP 地址
    ui_draw_text(12, 102, wifi_get_provisioning_ssid(), UI_COLOR_RGB565(55, 55, 55), UI_COLOR_RGB565(244, 237, 220), 1);
    ui_draw_text(18, 110, wifi_get_ap_ipv4_address(), UI_COLOR_RGB565(55, 55, 55), UI_COLOR_RGB565(244, 237, 220), 1);
    ui_draw_text(12, 118, "OPEN PORTAL", UI_COLOR_RGB565(255, 255, 255), UI_COLOR_RGB565(196, 60, 60), 1);
    
    return ui_present();
}

esp_err_t qr_clear(void)
{
    ui_clear(UI_COLOR_RGB565(0, 0, 0));
    return ui_present();
}
