#include "rgb_led.h"

#include "board_config.h"
#include "driver_common.h"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "led_strip.h"

static const char *TAG = "rgb_led";
static led_strip_handle_t s_strip;
static rgb_led_state_t s_state;
static bool s_blink_phase_on;
static uint64_t s_last_anim_us;
static uint64_t s_last_toggle_us;
static uint8_t s_breath_step;

static uint64_t rgb_now_us(void)
{
    return esp_timer_get_time();
}

static esp_err_t rgb_apply_all(uint8_t red, uint8_t green, uint8_t blue)
{
    const board_config_t *board = board_config_get();
    esp_err_t err = ESP_OK;

    if (s_strip == NULL) {
        return ESP_ERR_INVALID_STATE;
    }

    /* Panel is RGB-order WS2812; led_strip packs (R,G,B) args as wire [G,R,B]. */
    for (uint32_t i = 0; i < board->led.led_count; ++i) {
        err = led_strip_set_pixel(s_strip, i, green, red, blue);
        if (err != ESP_OK) {
            return err;
        }
    }
    return led_strip_refresh(s_strip);
}

esp_err_t rgb_led_init(void)
{
    const board_config_t *board = board_config_get();
    const int required_pins[] = {
        board->led.data,
    };

    ESP_RETURN_ON_ERROR(board_require_pins(TAG, required_pins, sizeof(required_pins) / sizeof(required_pins[0])), TAG, "rgb led pins not ready");
    if (board->led.led_count == 0U) {
        return ESP_ERR_INVALID_STATE;
    }

    led_strip_config_t strip_cfg = {
        .strip_gpio_num = board->led.data,
        .max_leds = board->led.led_count,
        .led_pixel_format = LED_PIXEL_FORMAT_GRB,
        .led_model = LED_MODEL_WS2812,
        .flags = {
            .invert_out = false,
        },
    };
    led_strip_rmt_config_t rmt_cfg = {
        .clk_src = RMT_CLK_SRC_DEFAULT,
        .resolution_hz = 10 * 1000 * 1000,
        .mem_block_symbols = 64,
        .flags = {
            .with_dma = false,
        },
    };

    ESP_RETURN_ON_ERROR(led_strip_new_rmt_device(&strip_cfg, &rmt_cfg, &s_strip), TAG, "create ws2812 strip failed");
    s_state = (rgb_led_state_t) { 0 };
    s_last_anim_us = rgb_now_us();
    ESP_RETURN_ON_ERROR(rgb_off(), TAG, "clear leds failed");
    ESP_LOGI(TAG, "WS2812 strip ready: gpio=%d count=%u", board->led.data, board->led.led_count);
    return ESP_OK;
}

esp_err_t rgb_set_color(uint8_t red, uint8_t green, uint8_t blue)
{
    s_state.red = red;
    s_state.green = green;
    s_state.blue = blue;
    s_state.mode = RGB_LED_MODE_SOLID;
    s_state.interval_ms = 0U;
    s_blink_phase_on = true;
    return rgb_apply_all(red, green, blue);
}

esp_err_t rgb_blink(uint32_t interval_ms, uint8_t count)
{
    (void)count;
    s_state.mode = RGB_LED_MODE_BLINK;
    s_state.interval_ms = (interval_ms > 0U) ? interval_ms : 500U;
    s_blink_phase_on = true;
    s_last_anim_us = rgb_now_us();
    s_last_toggle_us = s_last_anim_us;
    return rgb_apply_all(s_state.red, s_state.green, s_state.blue);
}

esp_err_t rgb_breathing(uint32_t period_ms)
{
    s_state.mode = RGB_LED_MODE_BREATHING;
    s_state.interval_ms = (period_ms > 0U) ? period_ms : 1200U;
    s_breath_step = 0U;
    s_last_anim_us = rgb_now_us();
    return ESP_OK;
}

esp_err_t rgb_off(void)
{
    s_state.mode = RGB_LED_MODE_OFF;
    s_state.red = 0U;
    s_state.green = 0U;
    s_state.blue = 0U;
    if (s_strip == NULL) {
        return ESP_OK;
    }
    return led_strip_clear(s_strip);
}

esp_err_t rgb_tick(void)
{
    uint64_t now_us;
    uint32_t elapsed_ms;

    if (s_strip == NULL) {
        return ESP_ERR_INVALID_STATE;
    }

    now_us = rgb_now_us();
    elapsed_ms = (uint32_t)((now_us - s_last_anim_us) / 1000ULL);
    if (elapsed_ms < 20U) {
        return ESP_OK;
    }
    s_last_anim_us = now_us;

    if (s_state.mode == RGB_LED_MODE_BLINK) {
        if (((now_us - s_last_toggle_us) / 1000ULL) >= s_state.interval_ms) {
            s_blink_phase_on = !s_blink_phase_on;
            s_last_toggle_us = now_us;
            if (s_blink_phase_on) {
                return rgb_apply_all(s_state.red, s_state.green, s_state.blue);
            }
            return led_strip_clear(s_strip);
        }
        return ESP_OK;
    }

    if (s_state.mode == RGB_LED_MODE_BREATHING) {
        uint32_t half_period = s_state.interval_ms / 2U;
        uint8_t scale;

        if (half_period == 0U) {
            half_period = 1U;
        }
        if (elapsed_ms >= (half_period / 16U)) {
            s_breath_step = (uint8_t)((s_breath_step + 1U) % 32U);
            if (s_breath_step < 16U) {
                scale = (uint8_t)((255U * s_breath_step) / 16U);
            } else {
                scale = (uint8_t)((255U * (31U - s_breath_step)) / 16U);
            }
            return rgb_apply_all((uint8_t)((uint16_t)s_state.red * scale / 255U),
                                 (uint8_t)((uint16_t)s_state.green * scale / 255U),
                                 (uint8_t)((uint16_t)s_state.blue * scale / 255U));
        }
    }

    return ESP_OK;
}

const rgb_led_state_t *rgb_get_state(void)
{
    return &s_state;
}
