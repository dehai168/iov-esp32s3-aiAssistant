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
#include "esp_log.h"
#include "esp_timer.h"
#include "event_bus.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "gif_player.h"
#include "provisioning_server.h"
#include "ui_manager.h"
#include "wifi_manager.h"
#include "websocket_client.h"

static const char *TAG = "task_manager";
static ai_client_t *s_ai_client;
static bool s_session_requested;
static uint64_t s_next_session_retry_us;
static uint64_t s_wifi_connected_since_us;

enum {
    TASK_MANAGER_TICK_DELAY_MS = 10U,
    TASK_MANAGER_SESSION_RETRY_MS = 8000U,
    TASK_MANAGER_WIFI_SETTLE_MS = 5000U,
    TASK_MANAGER_CONTROL_EVENT_TIMEOUT_MS = 50U,
};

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

static void task_manager_handle_session_disconnect(uint64_t now_us)
{
    s_session_requested = false;
    s_next_session_retry_us = now_us + (TASK_MANAGER_SESSION_RETRY_MS * 1000ULL);
    ESP_LOGW(TAG,
             "AI session disconnected, scheduling retry in %u ms",
             (unsigned)TASK_MANAGER_SESSION_RETRY_MS);
    task_manager_publish_event(APP_EVENT_AI_SESSION_STOPPED);
}

static void task_manager_audio_frame_ready(const uint8_t *buffer, size_t len, void *user_ctx)
{
    ai_client_t *client = (ai_client_t *)user_ctx;
    if ((client == NULL) || (client->ops == NULL) || (client->ops->send_audio == NULL)) {
        return;
    }
    if (!device_control_should_send_uplink()) {
        return;
    }
    /* Mute uplink only while TTS is streaming to avoid feeding speaker echo to ASR. */
    if (douyin_is_tts_active()) {
        return;
    }
    if (!ws_get_state()->connected) {
        return;
    }
    esp_err_t err = client->ops->send_audio(client, buffer, len);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "audio send failed: %s", esp_err_to_name(err));
    }
}

esp_err_t task_manager_init(void)
{
    s_session_requested = false;
    s_next_session_retry_us = 0U;
    s_wifi_connected_since_us = 0U;
    s_ai_client = ai_factory_get_default();
    if ((s_ai_client != NULL) && (s_ai_client->ops != NULL) && (s_ai_client->ops->init != NULL)) {
        (void)s_ai_client->ops->init(s_ai_client);
    }
    (void)audio_pipeline_set_encoded_callback(task_manager_audio_frame_ready, s_ai_client);
    return ESP_OK;
}

esp_err_t task_manager_tick(void)
{
    uint64_t now_us = esp_timer_get_time();
    bool can_request_session = now_us >= s_next_session_retry_us;
    bool wifi_connected = wifi_get_status() == WIFI_STATUS_CONNECTED;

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
        (app_state_get() == APP_STATE_WIFI_CONNECTED) &&
        !s_session_requested &&
        can_request_session &&
        (s_ai_client != NULL) &&
        (s_ai_client->ops != NULL) &&
        (s_ai_client->ops->start_session != NULL)) {
        ESP_LOGI(TAG, "Starting AI session");
        (void)provisioning_server_stop();
        (void)wifi_stop_provisioning_ap();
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

    if (wifi_get_status() != WIFI_STATUS_CONNECTED) {
        s_session_requested = false;
        s_next_session_retry_us = 0U;
    } else if (s_session_requested && !ws_get_state()->connected) {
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

    if (!device_control_is_sleeping() && gif_tick() && (ui_get_current_page() == UI_PAGE_MAIN)) {
        (void)ui_update_display();
    }

    esp_err_t dispatch_result = event_bus_dispatch_once(0U);
    vTaskDelay(pdMS_TO_TICKS(TASK_MANAGER_TICK_DELAY_MS));
    return dispatch_result;
}
