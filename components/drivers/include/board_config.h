#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define BOARD_PIN_UNUSED (-1)

typedef struct {
    int spi_mosi;
    int spi_sclk;
    int lcd_cs;
    int lcd_dc;
    int lcd_rst;
    int lcd_bl;
} board_lcd_pins_t;

typedef struct {
    int i2c_sda;
    int i2c_scl;
} board_i2c_pins_t;

typedef struct {
    int mclk;
    int bclk;
    int ws;
    int dout;
    int din;
    int pa_ctrl;
} board_i2s_pins_t;

typedef struct {
    int data;
    uint8_t led_count;
} board_led_pins_t;

typedef struct {
    int clk;
    int cmd;
    int d0;
    int d1;
    int d2;
    int d3;
    int cs;
} board_sd_pins_t;

typedef struct {
    int button_1;
    int button_2;
    int button_3;
} board_button_pins_t;

typedef struct {
    int bat_enable;
} board_power_pins_t;

typedef struct {
    board_lcd_pins_t lcd;
    board_i2c_pins_t i2c;
    board_i2s_pins_t i2s;
    board_led_pins_t led;
    board_sd_pins_t sd;
    board_button_pins_t buttons;
    board_power_pins_t power;
    bool pins_verified;
} board_config_t;

const board_config_t *board_config_get(void);

#ifdef __cplusplus
}
#endif
