#include "app_state_machine.h"

#include "audio_pipeline.h"
#include "conversation_manager.h"
#include "event_bus.h"
#include "gif_player.h"
#include "qr_code.h"
#include "rgb_led.h"
#include "ui_main_page.h"
#include "ui_manager.h"
#include "ui_wifi_status.h"
#include "wifi_manager.h"

static app_state_t s_state = APP_STATE_BOOT;

esp_err_t app_state_machine_init(void)
{
    s_state = APP_STATE_BOOT;
    return ESP_OK;
}

esp_err_t app_state_transition(app_state_t new_state)
{
    s_state = new_state;

    switch (new_state) {
    case APP_STATE_BOOT:
        return ESP_OK;
    case APP_STATE_WIFI_UNCONFIGURED:
        (void)rgb_set_color(255U, 0U, 0U);
        return ui_switch_page(UI_PAGE_QR_CONFIG);
    case APP_STATE_WIFI_CONNECTING:
        (void)rgb_blink(200U, 0U);
        (void)ui_wifi_status_show("Connecting...");
        return ui_switch_page(UI_PAGE_WIFI_STATUS);
    case APP_STATE_WIFI_FAILED:
        (void)rgb_blink(700U, 0U);
        (void)ui_wifi_status_show("Connect Fail");
        return ui_switch_page(UI_PAGE_WIFI_STATUS);
    case APP_STATE_WIFI_CONNECTED:
        (void)rgb_set_color(0U, 255U, 0U);
        (void)gif_load("/sdcard/gif/main_character.gif");
        (void)gif_play();
        return ui_switch_page(UI_PAGE_MAIN);
    case APP_STATE_AI_SESSION_ACTIVE:
        (void)rgb_breathing(1200U);
        (void)session_start();
        return audio_pipeline_start();
    case APP_STATE_ERROR:
    default:
        (void)rgb_set_color(255U, 64U, 0U);
        return ESP_OK;
    }
}

esp_err_t app_handle_event(const app_event_t *event)
{
    if (event == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    switch (event->id) {
    case APP_EVENT_WIFI_STATUS_CHANGED:
        if (wifi_get_status() == WIFI_STATUS_CONNECTED) {
            return app_state_transition(APP_STATE_WIFI_CONNECTED);
        }
        if (wifi_get_status() == WIFI_STATUS_CONNECTING) {
            return app_state_transition(APP_STATE_WIFI_CONNECTING);
        }
        if (wifi_get_status() == WIFI_STATUS_PROVISIONING) {
            return app_state_transition(APP_STATE_WIFI_UNCONFIGURED);
        }
        if (wifi_get_status() == WIFI_STATUS_DISCONNECTED) {
            const wifi_state_t *wifi_state = wifi_get_state();
            if ((wifi_state != NULL) && wifi_state->credentials_available) {
                return app_state_transition(APP_STATE_WIFI_FAILED);
            }
            return app_state_transition(APP_STATE_WIFI_UNCONFIGURED);
        }
        break;
    case APP_EVENT_AI_SESSION_STARTED:
        return app_state_transition(APP_STATE_AI_SESSION_ACTIVE);
    case APP_EVENT_AI_SESSION_STOPPED:
        (void)audio_pipeline_stop();
        (void)session_end();
        return app_state_transition(APP_STATE_WIFI_CONNECTED);
    case APP_EVENT_AI_TEXT_RECEIVED:
        (void)ui_main_page_set_status("AI replied", 0U);
        break;
    case APP_EVENT_SYSTEM_ERROR:
        return app_state_transition(APP_STATE_ERROR);
    default:
        break;
    }

    return ESP_OK;
}

app_state_t app_state_get(void)
{
    return s_state;
}
