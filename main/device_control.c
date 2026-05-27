#include "device_control.h"

#include "app_state_machine.h"
#include "audio_playback.h"
#include "button_input.h"
#include "config.h"
#include "esp_log.h"
#include "event_bus.h"
#include "event_types.h"
#include "gif_player.h"
#include "lcd_driver.h"
#include "rgb_led.h"
#include "ui_manager.h"
#include "wifi_manager.h"

static const char *TAG = "device_control";

enum {
    DEVICE_VOLUME_STEP = 8U,
    DEVICE_SLEEP_BLINK_MS = 700U,
    DEVICE_VOICE_WAKE_LEVEL = 22U,
    DEVICE_VOICE_WAKE_FRAMES = 4U,
    DEVICE_SAVED_BRIGHTNESS = 80U,
};

static bool s_sleeping;
static bool s_dialog_ready;
static bool s_subscribed;
static uint8_t s_saved_volume;
static uint8_t s_voice_wake_hits;
static uint8_t s_last_audio_level;

static void device_control_apply_active_led(void)
{
    (void)rgb_set_color(0U, 255U, 0U);
}

static void device_control_apply_sleep_led(void)
{
    (void)rgb_set_color(255U, 255U, 255U);
    (void)rgb_blink(DEVICE_SLEEP_BLINK_MS, 0U);
}

static void device_control_enter_sleep(void)
{
    if (s_sleeping || !s_dialog_ready) {
        return;
    }

    s_sleeping = true;
    s_voice_wake_hits = 0U;
    (void)lcd_set_brightness(0U);
    (void)rgb_off();
    device_control_apply_sleep_led();
    (void)gif_pause();
    ESP_LOGI(TAG, "device sleep: screen off, white blink");
}

static void device_control_exit_sleep(bool from_voice)
{
    if (!s_sleeping) {
        return;
    }

    s_sleeping = false;
    s_voice_wake_hits = 0U;
    (void)lcd_set_brightness(DEVICE_SAVED_BRIGHTNESS);
    device_control_apply_active_led();
    (void)gif_play();
    if (ui_get_current_page() == UI_PAGE_MAIN) {
        (void)ui_update_display();
    }
    ESP_LOGI(TAG, "device wake (%s)", from_voice ? "voice" : "button");
}

static void device_control_on_button(app_button_id_t button)
{
    if (!s_dialog_ready && button != APP_BUTTON_SLEEP_WAKE) {
        return;
    }

    switch (button) {
    case APP_BUTTON_VOLUME_DOWN:
        if (s_saved_volume > DEVICE_VOLUME_STEP) {
            s_saved_volume -= DEVICE_VOLUME_STEP;
        } else {
            s_saved_volume = 0U;
        }
        (void)audio_playback_set_volume(s_saved_volume);
        ESP_LOGI(TAG, "volume down -> %u", (unsigned)s_saved_volume);
        break;
    case APP_BUTTON_VOLUME_UP:
        if (s_saved_volume + DEVICE_VOLUME_STEP <= 100U) {
            s_saved_volume += DEVICE_VOLUME_STEP;
        } else {
            s_saved_volume = 100U;
        }
        (void)audio_playback_set_volume(s_saved_volume);
        ESP_LOGI(TAG, "volume up -> %u", (unsigned)s_saved_volume);
        break;
    case APP_BUTTON_SLEEP_WAKE:
        if (s_sleeping) {
            device_control_exit_sleep(false);
        } else if (s_dialog_ready) {
            device_control_enter_sleep();
        }
        break;
    default:
        break;
    }
}

static void device_control_event_handler(const app_event_t *event, void *user_ctx)
{
    (void)user_ctx;
    if (event == NULL) {
        return;
    }

    switch (event->id) {
    case APP_EVENT_WIFI_STATUS_CHANGED:
        if (wifi_get_status() != WIFI_STATUS_CONNECTED) {
            s_dialog_ready = false;
            s_sleeping = false;
            s_voice_wake_hits = 0U;
        }
        break;
    case APP_EVENT_AI_SESSION_STARTED:
        s_dialog_ready = true;
        s_sleeping = false;
        device_control_apply_active_led();
        break;
    case APP_EVENT_AI_SESSION_STOPPED:
        s_dialog_ready = false;
        s_sleeping = false;
        (void)rgb_off();
        break;
    case APP_EVENT_BUTTON_PRESSED:
        if ((event->payload != NULL) && (event->payload_size >= sizeof(app_button_id_t))) {
            device_control_on_button(*((const app_button_id_t *)event->payload));
        }
        break;
    case APP_EVENT_AUDIO_LEVEL_UPDATED:
        if (!s_sleeping || !s_dialog_ready) {
            break;
        }
        if ((event->payload != NULL) && (event->payload_size >= sizeof(uint8_t))) {
            s_last_audio_level = *((const uint8_t *)event->payload);
            if (s_last_audio_level >= DEVICE_VOICE_WAKE_LEVEL) {
                if (s_voice_wake_hits < 255U) {
                    ++s_voice_wake_hits;
                }
            } else {
                s_voice_wake_hits = 0U;
            }
            if (s_voice_wake_hits >= DEVICE_VOICE_WAKE_FRAMES) {
                device_control_exit_sleep(true);
            }
        }
        break;
    default:
        break;
    }
}

esp_err_t device_control_init(void)
{
    const app_config_t *config = app_config_get_default();

    s_sleeping = false;
    s_dialog_ready = false;
    s_voice_wake_hits = 0U;
    s_last_audio_level = 0U;
    s_saved_volume = config->audio.speaker_volume;

    if (!s_subscribed) {
        ESP_RETURN_ON_ERROR(event_bus_subscribe(APP_EVENT_NONE, device_control_event_handler, NULL),
                            TAG,
                            "subscribe device control events failed");
        s_subscribed = true;
    }
    return ESP_OK;
}

esp_err_t device_control_tick(void)
{
    (void)rgb_tick();
    return ESP_OK;
}

bool device_control_is_sleeping(void)
{
    return s_sleeping;
}

bool device_control_is_dialog_ready(void)
{
    return s_dialog_ready;
}

bool device_control_should_send_uplink(void)
{
    return s_dialog_ready && !s_sleeping;
}
