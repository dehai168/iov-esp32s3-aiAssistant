#include "board_config.h"

static const board_config_t s_board_config = {
    .lcd = {
        .spi_mosi = 39,
        .spi_sclk = 38,
        .lcd_cs = 21,
        .lcd_dc = 45,
        .lcd_rst = 40,
        .lcd_bl = 46,
    },
    .i2c = {
        .i2c_sda = 42,
        .i2c_scl = 41,
    },
    .i2s = {
        .mclk = 8,
        .bclk = 9,
        .ws = 10,
        .dout = 12,
        .din = 11,
        .pa_ctrl = 7,
    },
    .led = {
        .data = 48,
        .led_count = 8U,
    },
    .sd = {
        .clk = 16,
        .cmd = 15,
        .d0 = 17,
        .d1 = 18,
        .d2 = 13,
        .d3 = 14,
        .cs = BOARD_PIN_UNUSED,
    },
    .buttons = {
        .button_1 = 0,
        .button_2 = 5,
        .button_3 = 4,
    },
    .power = {
        .bat_enable = 2,
    },
    .pins_verified = true,
};

const board_config_t *board_config_get(void)
{
    return &s_board_config;
}
