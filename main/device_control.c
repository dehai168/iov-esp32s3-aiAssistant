#include "device_control.h"

#include "app_state_machine.h"
#include "audio_playback.h"
#include "button_input.h"
#include "config.h"
#include "esp_check.h"
#include "esp_log.h"
#include "event_bus.h"
#include "event_types.h"
#include "gif_player.h"
#include "lcd_driver.h"
#include "rgb_led.h"
#include "ui_manager.h"
#include "task_manager.h"
#include "wifi_manager.h"

static const char *TAG = "device_control";

static void device_control_button_callback(app_button_id_t button, void *user_ctx);

enum {
    DEVICE_VOLUME_STEP = 8U,
    DEVICE_SLEEP_BREATH_MS = 2200U,
    /* Sleep white breathing (~8% peak brightness). */
    DEVICE_SLEEP_LED_LEVEL = 20U,
    DEVICE_VOICE_WAKE_LEVEL = 22U,
    DEVICE_VOICE_WAKE_FRAMES = 4U,
    DEVICE_SAVED_BRIGHTNESS = 80U,
    DEVICE_GREEN_BREATH_MS = 1200U,
};

typedef enum {
    DEVICE_LED_FAULT_RED = 0,
    DEVICE_LED_ACTIVE_GREEN_BREATH,
    DEVICE_LED_SLEEP_WHITE_BREATH,
} device_led_mode_t;

static bool s_sleeping;
static bool s_dialog_ready;
static bool s_subscribed;
static uint8_t s_saved_volume;
static uint8_t s_voice_wake_hits;
static uint8_t s_last_audio_level;
static device_led_mode_t s_led_mode;

static bool device_control_wifi_ready(void)
{
    return wifi_sta_link_up();
}

static void device_control_apply_led_mode(device_led_mode_t mode)
{
    if (s_led_mode == mode) {
        return;
    }

    s_led_mode = mode;
    switch (mode) {
    case DEVICE_LED_FAULT_RED:
        (void)rgb_set_color(255U, 0U, 0U);
        break;
    case DEVICE_LED_ACTIVE_GREEN_BREATH:
        (void)rgb_set_color(0U, 255U, 0U);
        (void)rgb_breathing(DEVICE_GREEN_BREATH_MS);
        break;
    case DEVICE_LED_SLEEP_WHITE_BREATH:
        (void)rgb_set_color(DEVICE_SLEEP_LED_LEVEL, DEVICE_SLEEP_LED_LEVEL, DEVICE_SLEEP_LED_LEVEL);
        (void)rgb_breathing(DEVICE_SLEEP_BREATH_MS);
        break;
    default:
        break;
    }
}

static void device_control_refresh_led(void)
{
    if (s_sleeping) {
        device_control_apply_led_mode(DEVICE_LED_SLEEP_WHITE_BREATH);
        return;
    }

    if (s_dialog_ready) {
        device_control_apply_led_mode(DEVICE_LED_ACTIVE_GREEN_BREATH);
        return;
    }

    if (!device_control_wifi_ready()) {
        device_control_apply_led_mode(DEVICE_LED_FAULT_RED);
        return;
    }

    /* WiFi OK but Doubao session not ready yet. */
    device_control_apply_led_mode(DEVICE_LED_FAULT_RED);
}

static bool device_control_can_enter_sleep(void)
{
    if (s_sleeping) {
        return false;
    }

    return device_control_wifi_ready() || s_dialog_ready;
}

static void device_control_enter_sleep(void)
{
    if (!device_control_can_enter_sleep()) {
        ESP_LOGW(TAG,
                 "sleep ignored: sleeping=%d wifi=%d dialog=%d",
                 (int)s_sleeping,
                 (int)device_control_wifi_ready(),
                 (int)s_dialog_ready);
        return;
    }

    s_sleeping = true;
    s_voice_wake_hits = 0U;
    (void)lcd_set_brightness(0U);
    (void)gif_pause();
    device_control_refresh_led();
    {
        app_event_t event = { .id = APP_EVENT_DEVICE_SLEEP };
        (void)event_bus_publish(&event, 50U);
    }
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
    device_control_refresh_led();
    (void)gif_play();
    if (ui_get_current_page() == UI_PAGE_MAIN) {
        (void)ui_update_display();
    }
    {
        app_event_t event = { .id = APP_EVENT_DEVICE_WAKE };
        (void)event_bus_publish(&event, 50U);
    }
    (void)wifi_refresh_sta_status();
    task_manager_request_session_restart();
    ESP_LOGI(TAG, "device wake (%s)", from_voice ? "voice" : "button");
}

void device_control_handle_button(app_button_id_t button)
{
    switch (button) {
    case APP_BUTTON_VOLUME_DOWN:
        if (!s_dialog_ready && !s_sleeping) {
            return;
        }
        if (s_saved_volume > DEVICE_VOLUME_STEP) {
            s_saved_volume -= DEVICE_VOLUME_STEP;
        } else {
            s_saved_volume = 0U;
        }
        (void)audio_playback_set_volume(s_saved_volume);
        ESP_LOGI(TAG, "volume down -> %u", (unsigned)s_saved_volume);
        break;
    case APP_BUTTON_VOLUME_UP:
        if (!s_dialog_ready && !s_sleeping) {
            return;
        }
        if (s_saved_volume + DEVICE_VOLUME_STEP <= 100U) {
            s_saved_volume += DEVICE_VOLUME_STEP;
        } else {
            s_saved_volume = 100U;
        }
        (void)audio_playback_set_volume(s_saved_volume);
        ESP_LOGI(TAG, "volume up -> %u", (unsigned)s_saved_volume);
        break;
    case APP_BUTTON_SLEEP_WAKE:
        ESP_LOGI(TAG,
                 "sleep/wake key: sleeping=%d wifi=%d dialog=%d",
                 (int)s_sleeping,
                 (int)device_control_wifi_ready(),
                 (int)s_dialog_ready);
        if (s_sleeping) {
            device_control_exit_sleep(false);
        } else {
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
        device_control_refresh_led();
        break;
    case APP_EVENT_AI_SESSION_STARTED:
        s_dialog_ready = true;
        device_control_refresh_led();
        break;
    case APP_EVENT_AI_SESSION_STOPPED:
        s_dialog_ready = false;
        /* Keep s_sleeping across session teardown while in device sleep. */
        device_control_refresh_led();
        break;
    case APP_EVENT_AUDIO_LEVEL_UPDATED:
        if (!s_sleeping) {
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
    s_led_mode = DEVICE_LED_FAULT_RED;
    s_saved_volume = config->audio.speaker_volume;

    if (!s_subscribed) {
        ESP_RETURN_ON_ERROR(event_bus_subscribe(APP_EVENT_NONE, device_control_event_handler, NULL),
                            TAG,
                            "subscribe device control events failed");
        s_subscribed = true;
    }

    button_input_set_callback(device_control_button_callback, NULL);
    device_control_refresh_led();
    return ESP_OK;
}

static void device_control_button_callback(app_button_id_t button, void *user_ctx)
{
    (void)user_ctx;
    device_control_handle_button(button);
}

esp_err_t device_control_tick(void)
{
    return rgb_tick();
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
