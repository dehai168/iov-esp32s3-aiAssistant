#include "config.h"
#include "app_state_machine.h"
#include "audio_pipeline.h"
#include "board_power.h"
#include "conversation_manager.h"
#include "device_control.h"
#include "es8311_driver.h"
#include "es7210_driver.h"
#include "esp_check.h"
#include "esp_err.h"
#include "esp_log.h"
#include "event_bus.h"
#include "interrupt_handlers.h"
#include "i2s_audio.h"
#include "lcd_driver.h"
#include "logger.h"
#include "nvs_config.h"
#include "provisioning_server.h"
#include "qr_code.h"
#include "res_manager.h"
#include "rgb_led.h"
#include "sdcard_driver.h"
#include "task_manager.h"
#include "ui_main_page.h"
#include "ui_manager.h"
#include "ui_password_input.h"
#include "ui_wifi_select.h"
#include "ui_wifi_status.h"
#include "wifi_manager.h"

static const char *TAG = "app_main";
/* ES7210 TDM and ES8311 share I2S0; capture rate must match speaker/ASR (16 kHz). */
enum {
    APP_MIC_CAPTURE_RATE_HZ = 16000U,
};

static void app_event_forwarder(const app_event_t *event, void *user_ctx)
{
    (void)user_ctx;
    (void)app_handle_event(event);
}

static esp_err_t render_qr_page(void)
{
    char qr_payload[128];
    const char *ap_ssid = wifi_get_provisioning_ssid();
    const char *ap_ip = wifi_get_ap_ipv4_address();
    ESP_RETURN_ON_ERROR(qr_generate_wifi_config(ap_ssid[0] != '\0' ? ap_ssid : PROVISIONING_AP_SSID,
                                                ap_ip[0] != '\0' ? ap_ip : "192.168.4.1",
                                                qr_payload,
                                                sizeof(qr_payload)),
                        TAG,
                        "generate qr failed");
    return qr_display_on_screen(qr_payload);
}

static esp_err_t render_wifi_status_page(void)
{
    return ui_wifi_status_show("Connecting...");
}

static esp_err_t render_password_page(void)
{
    return ui_password_input_show("HOME WIFI");
}

static esp_err_t register_ui_pages(void)
{
    ESP_RETURN_ON_ERROR(ui_register_page(UI_PAGE_QR_CONFIG, render_qr_page), TAG, "register qr page failed");
    ESP_RETURN_ON_ERROR(ui_register_page(UI_PAGE_WIFI_SELECT, ui_wifi_select_show), TAG, "register wifi select page failed");
    ESP_RETURN_ON_ERROR(ui_register_page(UI_PAGE_WIFI_PASSWORD, render_password_page), TAG, "register password page failed");
    ESP_RETURN_ON_ERROR(ui_register_page(UI_PAGE_WIFI_STATUS, render_wifi_status_page), TAG, "register wifi status page failed");
    ESP_RETURN_ON_ERROR(ui_register_page(UI_PAGE_MAIN, ui_main_page_show), TAG, "register main page failed");
    return ESP_OK;
}

static esp_err_t app_bootstrap(void)
{
    esp_err_t err = logger_init();
    if (err != ESP_OK) {
        return err;
    }

    ESP_LOGI(TAG, "Bootstrapping %s", APP_DEVICE_NAME);

    err = event_bus_init();
    if (err != ESP_OK) {
        return err;
    }

    err = nvs_config_init();
    if (err != ESP_OK) {
        return err;
    }

    err = interrupt_handlers_init();
    if (err != ESP_OK) {
        return err;
    }

    err = board_power_init();
    if ((err != ESP_OK) && (err != ESP_ERR_NOT_SUPPORTED)) {
        return err;
    }
    if (err == ESP_ERR_NOT_SUPPORTED) {
        ESP_LOGW(TAG, "Board power hold is not configured");
    }

    err = lcd_init();
    if ((err != ESP_OK) && (err != ESP_ERR_NOT_SUPPORTED)) {
        return err;
    }
    if (err == ESP_ERR_NOT_SUPPORTED) {
        ESP_LOGW(TAG, "LCD init skipped until board pins are configured");
    }

    err = rgb_led_init();
    if ((err != ESP_OK) && (err != ESP_ERR_NOT_SUPPORTED)) {
        return err;
    }
    if (err == ESP_ERR_NOT_SUPPORTED) {
        ESP_LOGW(TAG, "RGB LED init skipped until board pins are configured");
    }

    err = es8311_init();
    if ((err != ESP_OK) && (err != ESP_ERR_NOT_SUPPORTED)) {
        return err;
    }
    if (err == ESP_ERR_NOT_SUPPORTED) {
        ESP_LOGW(TAG, "ES8311 init skipped until board pins are configured");
    }

    err = i2s_audio_setup_duplex(APP_MIC_CAPTURE_RATE_HZ);
    if (err == ESP_ERR_NOT_SUPPORTED) {
        ESP_LOGW(TAG, "I2S duplex init skipped until board pins are configured");
    } else if (err != ESP_OK) {
        ESP_LOGW(TAG, "I2S duplex init failed (%s), UI will continue", esp_err_to_name(err));
    }

    err = es7210_init(APP_MIC_CAPTURE_RATE_HZ);
    if (err == ESP_ERR_NOT_SUPPORTED) {
        ESP_LOGW(TAG, "ES7210 init skipped until board pins are configured");
    } else if (err != ESP_OK) {
        ESP_LOGW(TAG, "ES7210 init failed (%s), UI will continue", esp_err_to_name(err));
    }

    err = sdcard_init();
    if (err == ESP_ERR_NOT_SUPPORTED) {
        ESP_LOGW(TAG, "SD card init skipped until board pins are configured");
    } else if (err != ESP_OK) {
        // SD card initialization failed but continue boot to allow system to work without SD card
        ESP_LOGW(TAG, "SD card initialization failed (0x%x), system will continue without SD card support", err);
        err = ESP_OK;  // Don't treat SD card failure as fatal
    } else {
        ESP_LOGI(TAG, "SD card initialized successfully");
    }

    err = res_manager_init();
    if (err != ESP_OK) {
        return err;
    }

    err = wifi_init();
    if (err != ESP_OK) {
        return err;
    }

    err = ui_init();
    if (err != ESP_OK) {
        return err;
    }

    err = register_ui_pages();
    if (err != ESP_OK) {
        return err;
    }

    err = audio_pipeline_init();
    if (err != ESP_OK) {
        return err;
    }

    err = conversation_manager_init();
    if (err != ESP_OK) {
        return err;
    }

    err = app_state_machine_init();
    if (err != ESP_OK) {
        return err;
    }

    err = task_manager_init();
    if (err != ESP_OK) {
        return err;
    }

    err = device_control_init();
    if (err != ESP_OK) {
        return err;
    }

    err = event_bus_subscribe(APP_EVENT_NONE, app_event_forwarder, NULL);
    if (err != ESP_OK) {
        return err;
    }

    return ESP_OK;
}

void app_main(void)
{
    wifi_config_data_t wifi_config = { 0 };
    esp_err_t err = app_bootstrap();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "System bootstrap failed: %s", esp_err_to_name(err));
        return;
    }

    err = nvs_load_wifi_config(&wifi_config);
    if ((err == ESP_OK) && (wifi_config.ssid[0] != '\0') && wifi_config.auto_connect) {
        ESP_LOGI(TAG, "Found saved WiFi config for SSID: %s", wifi_config.ssid);
        (void)app_state_transition(APP_STATE_WIFI_CONNECTING);
        (void)wifi_connect(wifi_config.ssid, wifi_config.password);
    } else {
        ESP_LOGI(TAG, "No saved WiFi config found, entering provisioning state");
        (void)wifi_start_provisioning_ap(PROVISIONING_AP_SSID, PROVISIONING_AP_PASSWORD);
        (void)provisioning_server_start();
        (void)app_state_transition(APP_STATE_WIFI_UNCONFIGURED);
    }

    ESP_LOGI(TAG, "System ready. Entering cooperative main loop.");
    while (1) {
        (void)task_manager_tick();
    }
}
