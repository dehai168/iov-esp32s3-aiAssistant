#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    APP_EVENT_NONE = 0,
    APP_EVENT_WIFI_STATUS_CHANGED,
    APP_EVENT_WIFI_SCAN_COMPLETED,
    APP_EVENT_UI_PAGE_CHANGED,
    APP_EVENT_AUDIO_CAPTURE_STARTED,
    APP_EVENT_AUDIO_CAPTURE_STOPPED,
    APP_EVENT_AUDIO_LEVEL_UPDATED,
    APP_EVENT_AI_SESSION_STARTED,
    APP_EVENT_AI_SESSION_STOPPED,
    APP_EVENT_AI_TEXT_RECEIVED,
    APP_EVENT_BUTTON_PRESSED,
    APP_EVENT_DEVICE_SLEEP,
    APP_EVENT_DEVICE_WAKE,
    APP_EVENT_SYSTEM_ERROR,
} app_event_id_t;

typedef struct {
    app_event_id_t id;
    uint32_t timestamp_ms;
    void *payload;
    uint32_t payload_size;
} app_event_t;

#ifdef __cplusplus
}
#endif
