#include "es8311_driver.h"

#include "audio_i2c_bus.h"
#include "board_config.h"
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "driver_common.h"
#include "esp_check.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "es8311";
static const uint8_t ES8311_I2C_ADDRESS = 0x18;
static const uint8_t ES8311_REG_RESET = 0x00;
static const uint8_t ES8311_REG_CLK_MANAGER1 = 0x01;
static const uint8_t ES8311_REG_CLK_MANAGER2 = 0x02;
static const uint8_t ES8311_REG_CLK_MANAGER3 = 0x03;
static const uint8_t ES8311_REG_CLK_MANAGER4 = 0x04;
static const uint8_t ES8311_REG_CLK_MANAGER5 = 0x05;
static const uint8_t ES8311_REG_CLK_MANAGER6 = 0x06;
static const uint8_t ES8311_REG_CLK_MANAGER7 = 0x07;
static const uint8_t ES8311_REG_CLK_MANAGER8 = 0x08;
static const uint8_t ES8311_REG_SDP_IN = 0x09;
static const uint8_t ES8311_REG_SDP_OUT = 0x0A;
static const uint8_t ES8311_REG_SYSTEM0B = 0x0B;
static const uint8_t ES8311_REG_SYSTEM0C = 0x0C;
static const uint8_t ES8311_REG_SYSTEM_POWER = 0x0D;
static const uint8_t ES8311_REG_SYSTEM_PATH = 0x0E;
static const uint8_t ES8311_REG_SYSTEM_LP = 0x0F;
static const uint8_t ES8311_REG_SYSTEM10 = 0x10;
static const uint8_t ES8311_REG_SYSTEM11 = 0x11;
static const uint8_t ES8311_REG_SYSTEM12 = 0x12;
static const uint8_t ES8311_REG_SYSTEM13 = 0x13;
static const uint8_t ES8311_REG_SYSTEM14 = 0x14;
static const uint8_t ES8311_REG_ADC_CONTROL = 0x15;
static const uint8_t ES8311_REG_ADC_PGA = 0x16;
static const uint8_t ES8311_REG_ADC_VOLUME = 0x17;
static const uint8_t ES8311_REG_ADC_HPF1 = 0x1B;
static const uint8_t ES8311_REG_ADC_HPF2 = 0x1C;
static const uint8_t ES8311_REG_DAC_MUTE = 0x31;
static const uint8_t ES8311_REG_DAC_VOLUME = 0x32;
static const uint8_t ES8311_REG_DAC_RAMP = 0x37;
static const uint8_t ES8311_REG_GPIO44 = 0x44;
static const uint8_t ES8311_REG_GP45 = 0x45;
static i2c_master_bus_handle_t s_i2c_bus;
static i2c_master_dev_handle_t s_es8311_dev;
static es8311_state_t s_state = {
    .initialized = false,
    .bus_ready = false,
    .sample_rate_hz = 16000U,
    .mic_gain = 32U,
    .volume = 70U,
    .muted = false,
};

typedef struct {
    uint8_t clk_manager2;
    uint8_t clk_manager3;
    uint8_t clk_manager4;
    uint8_t clk_manager5;
    uint8_t clk_manager6;
    uint8_t clk_manager7;
    uint8_t clk_manager8;
} es8311_rate_cfg_t;

static uint8_t es8311_volume_to_reg(uint8_t volume_percent)
{
    return (uint8_t)((0xBFU * volume_percent) / 100U);
}

static uint8_t es8311_gain_to_pga(uint8_t gain_percent)
{
    if (gain_percent < 12U) {
        return 0x00U;
    }
    if (gain_percent < 25U) {
        return 0x01U;
    }
    if (gain_percent < 38U) {
        return 0x02U;
    }
    if (gain_percent < 50U) {
        return 0x03U;
    }
    if (gain_percent < 62U) {
        return 0x04U;
    }
    if (gain_percent < 75U) {
        return 0x05U;
    }
    if (gain_percent < 88U) {
        return 0x06U;
    }
    return 0x07U;
}

static bool es8311_get_rate_cfg(uint32_t rate_hz, es8311_rate_cfg_t *cfg)
{
    if (cfg == NULL) {
        return false;
    }

    switch (rate_hz) {
    case 8000U:
        cfg->clk_manager2 = 0x18U;
        cfg->clk_manager3 = 0x10U;
        cfg->clk_manager4 = 0x10U;
        cfg->clk_manager5 = 0x00U;
        cfg->clk_manager6 = 0x03U;
        cfg->clk_manager7 = 0x00U;
        cfg->clk_manager8 = 0xFFU;
        return true;
    case 16000U:
        cfg->clk_manager2 = 0x18U;
        cfg->clk_manager3 = 0x10U;
        cfg->clk_manager4 = 0x10U;
        cfg->clk_manager5 = 0x00U;
        cfg->clk_manager6 = 0x03U;
        cfg->clk_manager7 = 0x00U;
        cfg->clk_manager8 = 0xFFU;
        return true;
    case 24000U:
        cfg->clk_manager2 = 0x20U;
        cfg->clk_manager3 = 0x10U;
        cfg->clk_manager4 = 0x10U;
        cfg->clk_manager5 = 0x00U;
        cfg->clk_manager6 = 0x03U;
        cfg->clk_manager7 = 0x00U;
        cfg->clk_manager8 = 0xFFU;
        return true;
    case 32000U:
    case 44100U:
    case 48000U:
        cfg->clk_manager2 = 0x20U;
        cfg->clk_manager3 = 0x10U;
        cfg->clk_manager4 = 0x10U;
        cfg->clk_manager5 = 0x00U;
        cfg->clk_manager6 = 0x03U;
        cfg->clk_manager7 = 0x00U;
        cfg->clk_manager8 = 0xFFU;
        return true;
    default:
        return false;
    }
}

static esp_err_t es8311_write_reg(uint8_t reg, uint8_t value)
{
    uint8_t payload[2] = { reg, value };
    ESP_RETURN_ON_FALSE(s_es8311_dev != NULL, ESP_ERR_INVALID_STATE, TAG, "codec device not ready");
    return i2c_master_transmit(s_es8311_dev, payload, sizeof(payload), 100);
}

static esp_err_t es8311_apply_sample_rate(uint32_t rate_hz)
{
    es8311_rate_cfg_t cfg;
    ESP_RETURN_ON_FALSE(es8311_get_rate_cfg(rate_hz, &cfg), ESP_ERR_NOT_SUPPORTED, TAG, "unsupported sample rate");
    ESP_RETURN_ON_ERROR(es8311_write_reg(ES8311_REG_CLK_MANAGER2, cfg.clk_manager2), TAG, "write reg 0x02 failed");
    ESP_RETURN_ON_ERROR(es8311_write_reg(ES8311_REG_CLK_MANAGER5, cfg.clk_manager5), TAG, "write reg 0x05 failed");
    ESP_RETURN_ON_ERROR(es8311_write_reg(ES8311_REG_CLK_MANAGER3, cfg.clk_manager3), TAG, "write reg 0x03 failed");
    ESP_RETURN_ON_ERROR(es8311_write_reg(ES8311_REG_CLK_MANAGER4, cfg.clk_manager4), TAG, "write reg 0x04 failed");
    ESP_RETURN_ON_ERROR(es8311_write_reg(ES8311_REG_CLK_MANAGER6, cfg.clk_manager6), TAG, "write reg 0x06 failed");
    ESP_RETURN_ON_ERROR(es8311_write_reg(ES8311_REG_CLK_MANAGER7, cfg.clk_manager7), TAG, "write reg 0x07 failed");
    ESP_RETURN_ON_ERROR(es8311_write_reg(ES8311_REG_CLK_MANAGER8, cfg.clk_manager8), TAG, "write reg 0x08 failed");
    s_state.sample_rate_hz = rate_hz;
    return ESP_OK;
}

static esp_err_t es8311_apply_mic_gain(uint8_t gain)
{
    uint8_t reg_value = es8311_gain_to_pga(gain);
    ESP_RETURN_ON_ERROR(es8311_write_reg(ES8311_REG_ADC_PGA, reg_value), TAG, "write reg 0x14 failed");
    s_state.mic_gain = gain;
    return ESP_OK;
}

static esp_err_t es8311_apply_volume(uint8_t volume)
{
    ESP_RETURN_ON_ERROR(es8311_write_reg(ES8311_REG_DAC_VOLUME, es8311_volume_to_reg(volume)), TAG, "write reg 0x32 failed");
    s_state.volume = volume;
    return ESP_OK;
}

static esp_err_t es8311_apply_mute(bool enable)
{
    ESP_RETURN_ON_ERROR(es8311_write_reg(ES8311_REG_DAC_MUTE, enable ? 0x60U : 0x00U), TAG, "write reg 0x31 failed");
    s_state.muted = enable;
    return ESP_OK;
}

esp_err_t es8311_init(void)
{
    const board_config_t *board = board_config_get();
    const int required_pins[] = {
        board->i2c.i2c_sda,
        board->i2c.i2c_scl,
    };
    ESP_RETURN_ON_ERROR(board_require_pins(TAG, required_pins, sizeof(required_pins) / sizeof(required_pins[0])), TAG, "es8311 i2c pins not ready");

    ESP_RETURN_ON_ERROR(audio_i2c_bus_init(), TAG, "shared audio i2c init failed");
    s_i2c_bus = audio_i2c_bus_get_handle();
    ESP_RETURN_ON_FALSE(s_i2c_bus != NULL, ESP_ERR_INVALID_STATE, TAG, "audio i2c bus is null");

    if (s_es8311_dev == NULL) {
        ESP_RETURN_ON_ERROR(audio_i2c_bus_add_device(ES8311_I2C_ADDRESS, &s_es8311_dev), TAG, "add es8311 i2c device failed");
    }

    ESP_RETURN_ON_ERROR(i2c_master_probe(s_i2c_bus, ES8311_I2C_ADDRESS, 100), TAG, "probe es8311 failed");
    s_state.bus_ready = true;

    ESP_RETURN_ON_ERROR(es8311_write_reg(ES8311_REG_RESET, 0x1FU), TAG, "codec reset assert failed");
    vTaskDelay(pdMS_TO_TICKS(10));
    ESP_RETURN_ON_ERROR(es8311_write_reg(ES8311_REG_RESET, 0x00U), TAG, "codec reset release failed");
    vTaskDelay(pdMS_TO_TICKS(2));
    ESP_RETURN_ON_ERROR(es8311_write_reg(ES8311_REG_GPIO44, 0x08U), TAG, "write reg 0x44 failed");
    ESP_RETURN_ON_ERROR(es8311_write_reg(ES8311_REG_GPIO44, 0x08U), TAG, "write reg 0x44 retry failed");
    ESP_RETURN_ON_ERROR(es8311_write_reg(ES8311_REG_CLK_MANAGER1, 0x30U), TAG, "write reg 0x01 failed");
    ESP_RETURN_ON_ERROR(es8311_write_reg(ES8311_REG_CLK_MANAGER2, 0x00U), TAG, "write reg 0x02 init failed");
    ESP_RETURN_ON_ERROR(es8311_write_reg(ES8311_REG_CLK_MANAGER3, 0x10U), TAG, "write reg 0x03 init failed");
    ESP_RETURN_ON_ERROR(es8311_write_reg(ES8311_REG_ADC_PGA, 0x24U), TAG, "write reg 0x16 init failed");
    ESP_RETURN_ON_ERROR(es8311_write_reg(ES8311_REG_CLK_MANAGER4, 0x10U), TAG, "write reg 0x04 init failed");
    ESP_RETURN_ON_ERROR(es8311_write_reg(ES8311_REG_CLK_MANAGER5, 0x00U), TAG, "write reg 0x05 init failed");
    ESP_RETURN_ON_ERROR(es8311_write_reg(ES8311_REG_SYSTEM0B, 0x00U), TAG, "write reg 0x0B failed");
    ESP_RETURN_ON_ERROR(es8311_write_reg(ES8311_REG_SYSTEM0C, 0x00U), TAG, "write reg 0x0C failed");
    ESP_RETURN_ON_ERROR(es8311_write_reg(ES8311_REG_SYSTEM10, 0x1FU), TAG, "write reg 0x10 failed");
    ESP_RETURN_ON_ERROR(es8311_write_reg(ES8311_REG_SYSTEM11, 0x7FU), TAG, "write reg 0x11 failed");
    ESP_RETURN_ON_ERROR(es8311_write_reg(ES8311_REG_RESET, 0x80U), TAG, "codec state machine enable failed");
    ESP_RETURN_ON_ERROR(es8311_write_reg(ES8311_REG_CLK_MANAGER1, 0x3FU), TAG, "write reg 0x01 clock source failed");
    ESP_RETURN_ON_ERROR(es8311_apply_sample_rate(s_state.sample_rate_hz), TAG, "apply sample rate failed");
    ESP_RETURN_ON_ERROR(es8311_write_reg(ES8311_REG_SDP_IN, 0x0CU), TAG, "write reg 0x09 failed");
    ESP_RETURN_ON_ERROR(es8311_write_reg(ES8311_REG_SDP_OUT, 0x0CU), TAG, "write reg 0x0A failed");
    ESP_RETURN_ON_ERROR(es8311_write_reg(ES8311_REG_SYSTEM13, 0x10U), TAG, "write reg 0x13 failed");
    ESP_RETURN_ON_ERROR(es8311_write_reg(ES8311_REG_ADC_HPF1, 0x0AU), TAG, "write reg 0x1B failed");
    ESP_RETURN_ON_ERROR(es8311_write_reg(ES8311_REG_ADC_HPF2, 0x6AU), TAG, "write reg 0x1C failed");
    ESP_RETURN_ON_ERROR(es8311_write_reg(ES8311_REG_GPIO44, 0x58U), TAG, "write reg 0x44 route failed");
    ESP_RETURN_ON_ERROR(es8311_write_reg(ES8311_REG_ADC_VOLUME, 0xBFU), TAG, "write reg 0x17 failed");
    ESP_RETURN_ON_ERROR(es8311_write_reg(ES8311_REG_SYSTEM_PATH, 0x02U), TAG, "write reg 0x0E failed");
    ESP_RETURN_ON_ERROR(es8311_write_reg(ES8311_REG_SYSTEM12, 0x00U), TAG, "write reg 0x12 failed");
    ESP_RETURN_ON_ERROR(es8311_write_reg(ES8311_REG_SYSTEM14, 0x1AU), TAG, "write reg 0x14 failed");
    ESP_RETURN_ON_ERROR(es8311_write_reg(ES8311_REG_SYSTEM_LP, 0x00U), TAG, "write reg 0x0F failed");
    ESP_RETURN_ON_ERROR(es8311_write_reg(ES8311_REG_SYSTEM_POWER, 0x01U), TAG, "write reg 0x0D failed");
    ESP_RETURN_ON_ERROR(es8311_write_reg(ES8311_REG_ADC_CONTROL, 0x40U), TAG, "write reg 0x15 failed");
    ESP_RETURN_ON_ERROR(es8311_write_reg(ES8311_REG_DAC_RAMP, 0x08U), TAG, "write reg 0x37 failed");
    ESP_RETURN_ON_ERROR(es8311_write_reg(ES8311_REG_GP45, 0x00U), TAG, "write reg 0x45 failed");
    ESP_RETURN_ON_ERROR(es8311_apply_mic_gain(s_state.mic_gain), TAG, "apply mic gain failed");
    ESP_RETURN_ON_ERROR(es8311_apply_volume(s_state.volume), TAG, "apply volume failed");
    ESP_RETURN_ON_ERROR(es8311_apply_mute(false), TAG, "clear mute failed");

    if (board->i2s.pa_ctrl != BOARD_PIN_UNUSED) {
        gpio_config_t pa_cfg = {
            .pin_bit_mask = 1ULL << board->i2s.pa_ctrl,
            .mode = GPIO_MODE_OUTPUT,
            .pull_up_en = GPIO_PULLUP_DISABLE,
            .pull_down_en = GPIO_PULLDOWN_DISABLE,
            .intr_type = GPIO_INTR_DISABLE,
        };
        ESP_RETURN_ON_ERROR(gpio_config(&pa_cfg), TAG, "pa control gpio config failed");
        ESP_RETURN_ON_ERROR(gpio_set_level(board->i2s.pa_ctrl, 1), TAG, "pa control enable failed");
    }

    s_state.initialized = true;
    ESP_LOGI(TAG,
             "ES8311 initialized, addr=0x%02X i2c_sda=%d i2c_scl=%d pa_ctrl=%d",
             ES8311_I2C_ADDRESS,
             board->i2c.i2c_sda,
             board->i2c.i2c_scl,
             board->i2s.pa_ctrl);
    return ESP_OK;
}

esp_err_t es8311_set_sample_rate(uint32_t rate_hz)
{
    ESP_RETURN_ON_FALSE(rate_hz >= 8000U, ESP_ERR_INVALID_ARG, TAG, "sample rate too low");
    ESP_RETURN_ON_FALSE(s_state.initialized, ESP_ERR_INVALID_STATE, TAG, "es8311 not initialized");
    return es8311_apply_sample_rate(rate_hz);
}

esp_err_t es8311_set_mic_gain(uint8_t gain)
{
    ESP_RETURN_ON_FALSE(gain <= 100U, ESP_ERR_INVALID_ARG, TAG, "gain out of range");
    ESP_RETURN_ON_FALSE(s_state.initialized, ESP_ERR_INVALID_STATE, TAG, "es8311 not initialized");
    return es8311_apply_mic_gain(gain);
}

esp_err_t es8311_set_volume(uint8_t volume)
{
    ESP_RETURN_ON_FALSE(volume <= 100U, ESP_ERR_INVALID_ARG, TAG, "volume out of range");
    ESP_RETURN_ON_FALSE(s_state.initialized, ESP_ERR_INVALID_STATE, TAG, "es8311 not initialized");
    return es8311_apply_volume(volume);
}

esp_err_t es8311_mute(bool enable)
{
    ESP_RETURN_ON_FALSE(s_state.initialized, ESP_ERR_INVALID_STATE, TAG, "es8311 not initialized");
    return es8311_apply_mute(enable);
}

const es8311_state_t *es8311_get_state(void)
{
    return &s_state;
}
