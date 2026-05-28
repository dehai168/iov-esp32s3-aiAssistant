#include "app_state_machine.h"

#include "audio_pipeline.h"
#include "config.h"
#include "esp_check.h"
#include "conversation_manager.h"
#include "device_control.h"
#include "event_bus.h"
#include "provisioning_server.h"
#include "ui_avatar.h"
#include "ui_manager.h"
#include "ui_wifi_status.h"
#include "wifi_manager.h"

static app_state_t s_state = APP_STATE_BOOT;

static esp_err_t app_ensure_provisioning_portal(void)
{
    const wifi_state_t *wifi_state = wifi_get_state();

    if (wifi_sta_link_up()) {
        return ESP_OK;
    }
    if ((wifi_state != NULL) && wifi_state->provisioning_enabled) {
        return provisioning_server_start();
    }

    ESP_RETURN_ON_ERROR(wifi_start_provisioning_ap(PROVISIONING_AP_SSID, PROVISIONING_AP_PASSWORD),
                        "app_state",
                        "start provisioning ap failed");
    return provisioning_server_start();
}

esp_err_t app_state_machine_init(void)
{
    s_state = APP_STATE_BOOT;
    (void)ui_avatar_init();
    return ESP_OK;
}

esp_err_t app_state_transition(app_state_t new_state)
{
    s_state = new_state;

    switch (new_state) {
    case APP_STATE_BOOT:
        return ESP_OK;
    case APP_STATE_WIFI_UNCONFIGURED:
        (void)app_ensure_provisioning_portal();
        return ui_switch_page(UI_PAGE_QR_CONFIG);
    case APP_STATE_WIFI_CONNECTING:
        (void)ui_wifi_status_show("Connecting...");
        return ui_switch_page(UI_PAGE_WIFI_STATUS);
    case APP_STATE_WIFI_FAILED:
        (void)app_ensure_provisioning_portal();
        (void)ui_wifi_status_show("Connect Fail");
        return ui_switch_page(UI_PAGE_WIFI_STATUS);
    case APP_STATE_WIFI_CONNECTED:
        return ui_switch_page(UI_PAGE_MAIN);
    case APP_STATE_AI_SESSION_ACTIVE:
        (void)session_start();
        return audio_pipeline_start();
    case APP_STATE_ERROR:
    default:
        return ESP_OK;
    }
}

esp_err_t app_state_sync_wifi_link(void)
{
    if (wifi_sta_link_up()) {
        if ((s_state == APP_STATE_WIFI_UNCONFIGURED) || (s_state == APP_STATE_WIFI_CONNECTING) ||
            (s_state == APP_STATE_WIFI_FAILED)) {
            return app_state_transition(APP_STATE_WIFI_CONNECTED);
        }
        return ESP_OK;
    }

    if (s_state == APP_STATE_AI_SESSION_ACTIVE) {
        (void)audio_pipeline_stop();
        (void)session_end();
    }
    if ((s_state == APP_STATE_WIFI_CONNECTED) || (s_state == APP_STATE_AI_SESSION_ACTIVE)) {
        return app_state_transition(APP_STATE_WIFI_UNCONFIGURED);
    }

    return ESP_OK;
}

esp_err_t app_handle_event(const app_event_t *event)
{
    if (event == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    switch (event->id) {
    case APP_EVENT_WIFI_STATUS_CHANGED:
        if (wifi_sta_link_up()) {
            return app_state_transition(APP_STATE_WIFI_CONNECTED);
        }
        if (wifi_get_status() == WIFI_STATUS_CONNECTING) {
            return app_state_transition(APP_STATE_WIFI_CONNECTING);
        }
        if (wifi_get_status() == WIFI_STATUS_PROVISIONING) {
            (void)app_ensure_provisioning_portal();
            return app_state_transition(APP_STATE_WIFI_UNCONFIGURED);
        }
        (void)app_ensure_provisioning_portal();
        return app_state_transition(APP_STATE_WIFI_UNCONFIGURED);
    case APP_EVENT_AI_SESSION_STARTED:
        return app_state_transition(APP_STATE_AI_SESSION_ACTIVE);
    case APP_EVENT_AI_SESSION_STOPPED:
        if (!device_control_is_sleeping()) {
            (void)audio_pipeline_stop();
        }
        (void)session_end();
        if (wifi_sta_link_up()) {
            return app_state_transition(APP_STATE_WIFI_CONNECTED);
        }
        return app_state_transition(APP_STATE_WIFI_UNCONFIGURED);
    case APP_EVENT_AI_TEXT_RECEIVED:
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
