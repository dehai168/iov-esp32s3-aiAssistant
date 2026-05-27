#include "rgb_led.h"

#include "board_config.h"
#include "driver_common.h"
#include "esp_check.h"
#include "esp_log.h"

static const char *TAG = "rgb_led";
static rgb_led_state_t s_state;

esp_err_t rgb_led_init(void)
{
    const board_config_t *board = board_config_get();
    const int required_pins[] = {
        board->led.data,
    };
    ESP_RETURN_ON_ERROR(board_require_pins(TAG, required_pins, sizeof(required_pins) / sizeof(required_pins[0])), TAG, "rgb led pins not ready");
    s_state = (rgb_led_state_t) { 0 };
    ESP_LOGI(TAG, "RGB LED controller initialized, data=%d count=%u", board->led.data, board->led.led_count);
    return ESP_OK;
}

esp_err_t rgb_set_color(uint8_t red, uint8_t green, uint8_t blue)
{
    s_state.red = red;
    s_state.green = green;
    s_state.blue = blue;
    s_state.blinking = false;
    s_state.breathing = false;
    return ESP_OK;
}

esp_err_t rgb_blink(uint32_t interval_ms, uint8_t count)
{
    (void)interval_ms;
    (void)count;
    s_state.blinking = true;
    s_state.breathing = false;
    return ESP_OK;
}

esp_err_t rgb_breathing(uint32_t period_ms)
{
    (void)period_ms;
    s_state.breathing = true;
    s_state.blinking = false;
    return ESP_OK;
}

esp_err_t rgb_off(void)
{
    s_state = (rgb_led_state_t) { 0 };
    return ESP_OK;
}

const rgb_led_state_t *rgb_get_state(void)
{
    return &s_state;
}
