#include "task_manager.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ai_factory.h"
#include "audio_pipeline.h"
#include "douyin_api.h"
#include "app_state_machine.h"
#include "device_control.h"
#include "interrupt_handlers.h"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "event_bus.h"
#include "event_types.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "provisioning_server.h"
#include "ui_manager.h"
#include "wifi_manager.h"
#include "websocket_client.h"

static const char *TAG = "task_manager";
static ai_client_t *s_ai_client;
static bool s_session_requested;
static bool s_pending_session_end;
static uint64_t s_next_session_retry_us;
static uint64_t s_wifi_connected_since_us;
static bool s_wifi_link_prev;

enum {
    TASK_MANAGER_TICK_DELAY_MS = 10U,
    TASK_MANAGER_SESSION_RETRY_MS = 8000U,
    TASK_MANAGER_WIFI_SETTLE_MS = 5000U,
    TASK_MANAGER_CONTROL_EVENT_TIMEOUT_MS = 50U,
    TASK_MANAGER_UPLINK_FRAME_MAX_BYTES = 640U,
    TASK_MANAGER_TTS_KEEPALIVE_MS = 400U,
    TASK_MANAGER_TTS_ATTENUATION = 8,
};

static uint8_t s_tts_uplink_frame[TASK_MANAGER_UPLINK_FRAME_MAX_BYTES];
static uint32_t s_last_tts_keepalive_ms;

static void task_manager_publish_event(app_event_id_t event_id)
{
    app_event_t event = {
        .id = event_id,
        .payload = NULL,
        .payload_size = 0U,
    };
    esp_err_t err = event_bus_publish(&event, TASK_MANAGER_CONTROL_EVENT_TIMEOUT_MS);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "publish event %d failed: %s", (int)event_id, esp_err_to_name(err));
    }
}

static void task_manager_schedule_session_retry(uint64_t now_us, uint32_t delay_ms)
{
    uint64_t retry_at = now_us + ((uint64_t)delay_ms * 1000ULL);

    if ((s_next_session_retry_us == 0U) || (retry_at < s_next_session_retry_us)) {
        s_next_session_retry_us = retry_at;
    }
}

static void task_manager_handle_session_disconnect(uint64_t now_us)
{
    if (!s_session_requested) {
        return;
    }

    s_session_requested = false;
    task_manager_schedule_session_retry(now_us, TASK_MANAGER_SESSION_RETRY_MS);
    ESP_LOGW(TAG,
             "AI session disconnected, scheduling retry in %u ms",
             (unsigned)TASK_MANAGER_SESSION_RETRY_MS);
    task_manager_publish_event(APP_EVENT_AI_SESSION_STOPPED);
}

static void task_manager_prepare_for_session_start(void)
{
    app_state_t state = app_state_get();

    if ((state == APP_STATE_AI_SESSION_ACTIVE) || (state == APP_STATE_ERROR)) {
        (void)app_state_transition(APP_STATE_WIFI_CONNECTED);
    }
}

static void task_manager_event_handler(const app_event_t *event, void *user_ctx)
{
    (void)user_ctx;
    if (event == NULL) {
        return;
    }

    switch (event->id) {
    case APP_EVENT_AI_SESSION_STOPPED:
        s_session_requested = false;
        if (!device_control_is_sleeping()) {
            task_manager_prepare_for_session_start();
            task_manager_schedule_session_retry(esp_timer_get_time(), 0U);
            ESP_LOGW(TAG, "AI session stopped, scheduling reconnect");
        }
        break;
    case APP_EVENT_DEVICE_SLEEP:
        s_pending_session_end = true;
        s_session_requested = false;
        ESP_LOGI(TAG, "device sleep: ending AI session");
        break;
    case APP_EVENT_DEVICE_WAKE:
        task_manager_request_session_restart();
        ESP_LOGI(TAG, "device wake: scheduling AI session restart");
        break;
    default:
        break;
    }
}

void task_manager_request_session_restart(void)
{
    (void)wifi_refresh_sta_status();
    s_session_requested = false;
    task_manager_prepare_for_session_start();
    task_manager_schedule_session_retry(esp_timer_get_time(), 0U);
}

static void task_manager_dispatch_events(void)
{
    for (unsigned i = 0U; i < 8U; ++i) {
        if (event_bus_dispatch_once(0U) != ESP_OK) {
            break;
        }
    }
}

static esp_err_t task_manager_send_audio(ai_client_t *client, const uint8_t *buffer, size_t len)
{
    if ((client == NULL) || (client->ops == NULL) || (client->ops->send_audio == NULL)) {
        return ESP_ERR_INVALID_STATE;
    }
    if (!douyin_is_session_active()) {
        return ESP_ERR_INVALID_STATE;
    }
    if (!ws_get_state()->connected) {
        return ESP_ERR_INVALID_STATE;
    }
    return client->ops->send_audio(client, buffer, len);
}

static size_t task_manager_clip_frame_len(size_t len)
{
    if (len > sizeof(s_tts_uplink_frame)) {
        return sizeof(s_tts_uplink_frame);
    }
    return len;
}

static void task_manager_send_tts_keepalive(ai_client_t *client, const uint8_t *buffer, size_t len)
{
    uint32_t now_ms = (uint32_t)(xTaskGetTickCount() * portTICK_PERIOD_MS);

    if ((now_ms - s_last_tts_keepalive_ms) < TASK_MANAGER_TTS_KEEPALIVE_MS) {
        return;
    }
    s_last_tts_keepalive_ms = now_ms;

    size_t clipped = task_manager_clip_frame_len(len);
    const int16_t *src = (const int16_t *)buffer;
    int16_t *dst = (int16_t *)s_tts_uplink_frame;
    size_t samples = clipped / sizeof(int16_t);

    for (size_t i = 0; i < samples; ++i) {
        dst[i] = (int16_t)(src[i] / TASK_MANAGER_TTS_ATTENUATION);
    }

    esp_err_t err = task_manager_send_audio(client, s_tts_uplink_frame, clipped);
    if ((err != ESP_OK) && (err != ESP_ERR_INVALID_STATE)) {
        ESP_LOGW(TAG, "tts keepalive send failed: %s", esp_err_to_name(err));
    }
}

static void task_manager_audio_frame_ready(const uint8_t *buffer, size_t len, void *user_ctx)
{
    ai_client_t *client = (ai_client_t *)user_ctx;
    if ((client == NULL) || (len == 0U)) {
        return;
    }

    if (device_control_is_sleeping() || !device_control_should_send_uplink()) {
        return;
    }
    /* Attenuated mic while TTS audio plays: keeps ASR alive without flooding the socket. */
    if (douyin_is_tts_active()) {
        task_manager_send_tts_keepalive(client, buffer, len);
        return;
    }

    esp_err_t err = task_manager_send_audio(client, buffer, len);
    if ((err != ESP_OK) && (err != ESP_ERR_INVALID_STATE)) {
        ESP_LOGW(TAG, "audio send failed: %s", esp_err_to_name(err));
    }
}

esp_err_t task_manager_init(void)
{
    s_session_requested = false;
    s_pending_session_end = false;
    s_next_session_retry_us = 0U;
    s_wifi_connected_since_us = 0U;
    s_wifi_link_prev = false;
    s_ai_client = ai_factory_get_default();
    if ((s_ai_client != NULL) && (s_ai_client->ops != NULL) && (s_ai_client->ops->init != NULL)) {
        (void)s_ai_client->ops->init(s_ai_client);
    }
    (void)audio_pipeline_set_encoded_callback(task_manager_audio_frame_ready, s_ai_client);
    ESP_RETURN_ON_ERROR(event_bus_subscribe(APP_EVENT_NONE, task_manager_event_handler, NULL),
                        TAG,
                        "subscribe task manager events failed");
    return ESP_OK;
}

esp_err_t task_manager_tick(void)
{
    uint64_t now_us = esp_timer_get_time();
    bool can_request_session = now_us >= s_next_session_retry_us;

    task_manager_dispatch_events();

    if (s_pending_session_end) {
        s_pending_session_end = false;
        s_session_requested = false;
        if ((s_ai_client != NULL) && (s_ai_client->ops != NULL) && (s_ai_client->ops->end_session != NULL)) {
            (void)s_ai_client->ops->end_session(s_ai_client);
        }
    }
    douyin_process_pending();
    bool wifi_connected = wifi_sta_link_up();

    if (wifi_connected != s_wifi_link_prev) {
        s_wifi_link_prev = wifi_connected;
        (void)app_state_sync_wifi_link();
    }

    if (wifi_connected) {
        if (s_wifi_connected_since_us == 0U) {
            s_wifi_connected_since_us = now_us;
            ESP_LOGI(TAG,
                     "WiFi connected, waiting %u ms before starting AI session",
                     (unsigned)TASK_MANAGER_WIFI_SETTLE_MS);
        }
    } else {
        s_wifi_connected_since_us = 0U;
    }

    bool wifi_settled = wifi_connected &&
                        (s_wifi_connected_since_us != 0U) &&
                        (now_us >= (s_wifi_connected_since_us + (TASK_MANAGER_WIFI_SETTLE_MS * 1000ULL)));

    if (wifi_settled &&
        !device_control_is_sleeping() &&
        !s_session_requested &&
        can_request_session &&
        ((app_state_get() == APP_STATE_WIFI_CONNECTED) || (app_state_get() == APP_STATE_AI_SESSION_ACTIVE)) &&
        (s_ai_client != NULL) &&
        (s_ai_client->ops != NULL) &&
        (s_ai_client->ops->start_session != NULL)) {
        task_manager_prepare_for_session_start();
        ESP_LOGI(TAG, "Starting AI session");
        if ((wifi_get_state() != NULL) && wifi_get_state()->provisioning_enabled) {
            (void)provisioning_server_stop();
            (void)wifi_stop_provisioning_ap();
        }
        esp_err_t err = s_ai_client->ops->start_session(s_ai_client);
        if (err == ESP_OK) {
            s_session_requested = true;
            ESP_LOGI(TAG, "AI session request sent");
        } else {
            ESP_LOGW(TAG,
                     "AI session start failed: %s, retry in %u ms",
                     esp_err_to_name(err),
                     (unsigned)TASK_MANAGER_SESSION_RETRY_MS);
            s_next_session_retry_us = now_us + (TASK_MANAGER_SESSION_RETRY_MS * 1000ULL);
        }
    }

    if (!wifi_sta_link_up()) {
        s_session_requested = false;
        s_next_session_retry_us = 0U;
    } else if (s_session_requested && !ws_get_state()->connected) {
        task_manager_handle_session_disconnect(now_us);
    } else if (s_session_requested &&
               !device_control_is_sleeping() &&
               !douyin_is_session_active() &&
               !ws_get_state()->connected &&
               can_request_session) {
        ESP_LOGW(TAG, "AI session stale, reconnecting");
        task_manager_handle_session_disconnect(now_us);
    }

    if (audio_pipeline_get_state() == AUDIO_PIPELINE_RUNNING) {
        (void)audio_pipeline_process();
    }
    if ((s_ai_client != NULL) && (s_ai_client->ops != NULL) && (s_ai_client->ops->poll != NULL)) {
        (void)s_ai_client->ops->poll(s_ai_client);
    }

    (void)device_control_tick();
    (void)interrupt_handlers_poll();

    vTaskDelay(pdMS_TO_TICKS(TASK_MANAGER_TICK_DELAY_MS));
    return ESP_OK;
}
