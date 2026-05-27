#include "button_input.h"

#include "board_config.h"
#include "driver/gpio.h"
#include "driver_common.h"
#include "esp_check.h"
#include "esp_log.h"
#include "event_bus.h"
#include "event_types.h"
#include "freertos/FreeRTOS.h"

static const char *TAG = "button_input";

enum {
    BUTTON_DEBOUNCE_MS = 50U,
    BUTTON_ACTIVE_LEVEL = 0,
};

typedef struct {
    int gpio;
    app_button_id_t id;
    bool last_raw_pressed;
    bool last_stable_pressed;
    uint32_t last_edge_ms;
} button_channel_t;

static button_channel_t s_buttons[APP_BUTTON_COUNT];

static uint32_t button_now_ms(void)
{
    return (uint32_t)(xTaskGetTickCount() * portTICK_PERIOD_MS);
}

static void button_publish(app_button_id_t id)
{
    app_event_t event = {
        .id = APP_EVENT_BUTTON_PRESSED,
        .payload = &id,
        .payload_size = sizeof(id),
    };
    esp_err_t err = event_bus_publish(&event, 0U);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "publish button %d failed: %s", (int)id, esp_err_to_name(err));
    }
}

esp_err_t button_input_init(void)
{
    const board_config_t *board = board_config_get();
    const int gpio_pins[APP_BUTTON_COUNT] = {
        board->buttons.button_1,
        board->buttons.button_2,
        board->buttons.button_3,
    };

    for (size_t i = 0; i < APP_BUTTON_COUNT; ++i) {
        if (gpio_pins[i] == BOARD_PIN_UNUSED) {
            ESP_LOGW(TAG, "button %u not configured", (unsigned)i);
            continue;
        }
        gpio_config_t cfg = {
            .pin_bit_mask = 1ULL << gpio_pins[i],
            .mode = GPIO_MODE_INPUT,
            .pull_up_en = GPIO_PULLUP_ENABLE,
            .pull_down_en = GPIO_PULLDOWN_DISABLE,
            .intr_type = GPIO_INTR_DISABLE,
        };
        ESP_RETURN_ON_ERROR(gpio_config(&cfg), TAG, "button gpio config failed");
        s_buttons[i].gpio = gpio_pins[i];
        s_buttons[i].id = (app_button_id_t)i;
        s_buttons[i].last_raw_pressed = false;
        s_buttons[i].last_stable_pressed = false;
        s_buttons[i].last_edge_ms = button_now_ms();
    }

    ESP_LOGI(TAG,
             "buttons ready: vol-=%d sleep=%d vol+=%d (active low)",
             board->buttons.button_1,
             board->buttons.button_2,
             board->buttons.button_3);
    return ESP_OK;
}

esp_err_t button_input_poll(void)
{
    uint32_t now_ms = button_now_ms();

    for (size_t i = 0; i < APP_BUTTON_COUNT; ++i) {
        if (s_buttons[i].gpio == BOARD_PIN_UNUSED) {
            continue;
        }

        bool pressed = gpio_get_level(s_buttons[i].gpio) == BUTTON_ACTIVE_LEVEL;
        if (pressed != s_buttons[i].last_raw_pressed) {
            s_buttons[i].last_raw_pressed = pressed;
            s_buttons[i].last_edge_ms = now_ms;
        } else if ((now_ms - s_buttons[i].last_edge_ms) >= BUTTON_DEBOUNCE_MS) {
            if (pressed != s_buttons[i].last_stable_pressed) {
                s_buttons[i].last_stable_pressed = pressed;
                if (pressed) {
                    ESP_LOGI(TAG, "button pressed: %d", (int)s_buttons[i].id);
                    button_publish(s_buttons[i].id);
                }
            }
        }
    }
    return ESP_OK;
}
