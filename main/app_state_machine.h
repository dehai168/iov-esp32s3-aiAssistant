#pragma once

#include "esp_err.h"
#include "event_types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    APP_STATE_BOOT = 0,
    APP_STATE_WIFI_UNCONFIGURED,
    APP_STATE_WIFI_CONNECTING,
    APP_STATE_WIFI_FAILED,
    APP_STATE_WIFI_CONNECTED,
    APP_STATE_AI_SESSION_ACTIVE,
    APP_STATE_ERROR,
} app_state_t;

esp_err_t app_state_machine_init(void);
esp_err_t app_state_transition(app_state_t new_state);
esp_err_t app_state_sync_wifi_link(void);
esp_err_t app_handle_event(const app_event_t *event);
app_state_t app_state_get(void);

#ifdef __cplusplus
}
#endif
