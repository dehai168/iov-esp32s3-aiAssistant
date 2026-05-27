#include "audio_i2c_bus.h"

#include "board_config.h"
#include "driver_common.h"
#include "esp_check.h"

static const char *TAG = "audio_i2c_bus";
static i2c_master_bus_handle_t s_i2c_bus;

esp_err_t audio_i2c_bus_init(void)
{
    const board_config_t *board = board_config_get();
    const int required_pins[] = {
        board->i2c.i2c_sda,
        board->i2c.i2c_scl,
    };

    ESP_RETURN_ON_ERROR(board_require_pins(TAG, required_pins, sizeof(required_pins) / sizeof(required_pins[0])), TAG, "audio i2c pins not ready");
    if (s_i2c_bus != NULL) {
        return ESP_OK;
    }

    i2c_master_bus_config_t bus_cfg = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = board->i2c.i2c_sda,
        .scl_io_num = board->i2c.i2c_scl,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    return i2c_new_master_bus(&bus_cfg, &s_i2c_bus);
}

esp_err_t audio_i2c_bus_add_device(uint8_t device_address, i2c_master_dev_handle_t *out_handle)
{
    i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = device_address,
        .scl_speed_hz = 100000,
    };

    ESP_RETURN_ON_FALSE(out_handle != NULL, ESP_ERR_INVALID_ARG, TAG, "device handle pointer is null");
    ESP_RETURN_ON_ERROR(audio_i2c_bus_init(), TAG, "audio i2c bus init failed");
    return i2c_master_bus_add_device(s_i2c_bus, &dev_cfg, out_handle);
}

i2c_master_bus_handle_t audio_i2c_bus_get_handle(void)
{
    return s_i2c_bus;
}
