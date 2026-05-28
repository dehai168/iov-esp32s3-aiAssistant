#include "button_input.h"

#include "board_config.h"
#include "driver/gpio.h"
#include "driver_common.h"
#include "esp_check.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"

static const char *TAG = "button_input";

enum {
    BUTTON_DEBOUNCE_MS = 50U,
};

typedef struct {
    int gpio;
    app_button_id_t id;
    int active_level;
    bool last_raw_pressed;
    bool last_stable_pressed;
    uint32_t last_edge_ms;
} button_channel_t;

static button_channel_t s_buttons[APP_BUTTON_COUNT];
static button_input_callback_t s_callback;
static void *s_callback_ctx;

static uint32_t button_now_ms(void)
{
    return (uint32_t)(xTaskGetTickCount() * portTICK_PERIOD_MS);
}

static void button_notify(app_button_id_t id)
{
    if (s_callback != NULL) {
        s_callback(id, s_callback_ctx);
    }
}

esp_err_t button_input_init(void)
{
    const board_config_t *board = board_config_get();
    const struct {
        int gpio;
        app_button_id_t id;
    /* LCD mirror flips perceived left/right: GPIO0 is physical left (vol-), GPIO4 is physical right (vol+). */
    } resolved[APP_BUTTON_COUNT] = {
        { .gpio = board->buttons.button_1, .id = APP_BUTTON_VOLUME_DOWN },
        { .gpio = board->buttons.button_2, .id = APP_BUTTON_SLEEP_WAKE },
        { .gpio = board->buttons.button_3, .id = APP_BUTTON_VOLUME_UP },
    };

    for (size_t i = 0; i < APP_BUTTON_COUNT; ++i) {
        s_buttons[i].gpio = BOARD_PIN_UNUSED;
        if (resolved[i].gpio == BOARD_PIN_UNUSED) {
            ESP_LOGW(TAG, "button slot %u not configured", (unsigned)i);
            continue;
        }
        gpio_config_t cfg = {
            .pin_bit_mask = 1ULL << resolved[i].gpio,
            .mode = GPIO_MODE_INPUT,
            .pull_up_en = GPIO_PULLUP_ENABLE,
            .pull_down_en = GPIO_PULLDOWN_DISABLE,
            .intr_type = GPIO_INTR_DISABLE,
        };
        ESP_RETURN_ON_ERROR(gpio_config(&cfg), TAG, "button gpio config failed");
        s_buttons[i].gpio = resolved[i].gpio;
        s_buttons[i].id = resolved[i].id;
        {
            int idle_level = gpio_get_level(resolved[i].gpio);
            int sample_level = gpio_get_level(resolved[i].gpio);

            vTaskDelay(pdMS_TO_TICKS(5));
            sample_level = gpio_get_level(resolved[i].gpio);
            s_buttons[i].active_level = (idle_level == 0) ? 1 : 0;
            if (idle_level != sample_level) {
                ESP_LOGW(TAG, "button gpio=%d unstable idle sample, using active_level=%d",
                         resolved[i].gpio,
                         s_buttons[i].active_level);
            }
        }
        s_buttons[i].last_raw_pressed = false;
        s_buttons[i].last_stable_pressed = false;
        s_buttons[i].last_edge_ms = button_now_ms();
        ESP_LOGI(TAG,
                 "button id=%d gpio=%d idle=%d active_level=%d",
                 (int)s_buttons[i].id,
                 s_buttons[i].gpio,
                 gpio_get_level(s_buttons[i].gpio),
                 s_buttons[i].active_level);
    }

    ESP_LOGI(TAG, "buttons mapped: left(vol-)=%d mid(sleep)=%d right(vol+)=%d",
             board->buttons.button_1,
             board->buttons.button_2,
             board->buttons.button_3);
    return ESP_OK;
}

void button_input_set_callback(button_input_callback_t callback, void *user_ctx)
{
    s_callback = callback;
    s_callback_ctx = user_ctx;
}

esp_err_t button_input_poll(void)
{
    uint32_t now_ms = button_now_ms();

    for (size_t i = 0; i < APP_BUTTON_COUNT; ++i) {
        if (s_buttons[i].gpio == BOARD_PIN_UNUSED) {
            continue;
        }

        bool pressed = gpio_get_level(s_buttons[i].gpio) == s_buttons[i].active_level;
        if (pressed != s_buttons[i].last_raw_pressed) {
            s_buttons[i].last_raw_pressed = pressed;
            s_buttons[i].last_edge_ms = now_ms;
        } else if ((now_ms - s_buttons[i].last_edge_ms) >= BUTTON_DEBOUNCE_MS) {
            if (pressed != s_buttons[i].last_stable_pressed) {
                s_buttons[i].last_stable_pressed = pressed;
                if (pressed) {
                    ESP_LOGI(TAG, "button pressed: id=%d gpio=%d", (int)s_buttons[i].id, s_buttons[i].gpio);
                    button_notify(s_buttons[i].id);
                }
            }
        }
    }
    return ESP_OK;
}
