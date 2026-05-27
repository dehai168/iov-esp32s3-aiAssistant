#include "es7210_driver.h"

#include "audio_i2c_bus.h"
#include "board_config.h"
#include "config.h"
#include "driver/i2s_common.h"
#include "esp_check.h"
#include "esp_codec_dev.h"
#include "esp_codec_dev_defaults.h"
#include "esp_log.h"
#include "i2s_audio.h"

static const char *TAG = "es7210";
static esp_codec_dev_handle_t s_codec_handle;
static const audio_codec_ctrl_if_t *s_ctrl_if;
static const audio_codec_data_if_t *s_data_if;
static const audio_codec_if_t *s_codec_if;
static es7210_state_t s_state = {
    .initialized = false,
    .bus_ready = false,
    .sample_rate_hz = 16000U,
    .mic_gain = 78U,
    .channel_count = 2U,
};

static uint8_t es7210_gain_to_db(uint8_t gain_percent)
{
    return (uint8_t)((37U * gain_percent) / 100U);
}

esp_err_t es7210_init(uint32_t sample_rate_hz)
{
    const board_config_t *board = board_config_get();
    const app_config_t *app_config = app_config_get_default();
    i2c_master_bus_handle_t i2c_bus;
    i2s_chan_handle_t rx_handle;

    if ((app_config != NULL) && (app_config->audio.mic_gain <= 100U)) {
        s_state.mic_gain = app_config->audio.mic_gain;
    }

    ESP_RETURN_ON_FALSE(sample_rate_hz >= 8000U, ESP_ERR_INVALID_ARG, TAG, "sample rate too low");
    ESP_RETURN_ON_ERROR(audio_i2c_bus_init(), TAG, "shared audio i2c init failed");
    i2c_bus = audio_i2c_bus_get_handle();
    ESP_RETURN_ON_FALSE(i2c_bus != NULL, ESP_ERR_INVALID_STATE, TAG, "audio i2c bus is null");
    s_state.bus_ready = true;

    rx_handle = i2s_audio_get_rx_handle();
    ESP_RETURN_ON_FALSE(rx_handle != NULL, ESP_ERR_INVALID_STATE, TAG, "i2s rx handle not ready");

    if (s_ctrl_if == NULL) {
        audio_codec_i2c_cfg_t i2c_cfg = {
            .port = I2C_NUM_0,
            .addr = ES7210_CODEC_DEFAULT_ADDR,
            .bus_handle = i2c_bus,
        };
        s_ctrl_if = audio_codec_new_i2c_ctrl(&i2c_cfg);
        ESP_RETURN_ON_FALSE(s_ctrl_if != NULL, ESP_FAIL, TAG, "create es7210 i2c ctrl failed");
    }

    if (s_data_if == NULL) {
        audio_codec_i2s_cfg_t i2s_cfg = {
            .port = I2S_NUM_0,
            .rx_handle = rx_handle,
            .tx_handle = NULL,
        };
        s_data_if = audio_codec_new_i2s_data(&i2s_cfg);
        ESP_RETURN_ON_FALSE(s_data_if != NULL, ESP_FAIL, TAG, "create es7210 i2s data failed");
    }

    if (s_codec_if == NULL) {
        es7210_codec_cfg_t es7210_cfg = {
            .ctrl_if = s_ctrl_if,
            .master_mode = false,
            .mic_selected = ES7210_SEL_MIC1 | ES7210_SEL_MIC2,
            .mclk_src = ES7210_MCLK_FROM_PAD,
            .mclk_div = I2S_MCLK_MULTIPLE_256,
        };
        s_codec_if = es7210_codec_new(&es7210_cfg);
        ESP_RETURN_ON_FALSE(s_codec_if != NULL, ESP_FAIL, TAG, "create es7210 codec interface failed");
    }

    if (s_codec_handle == NULL) {
        esp_codec_dev_cfg_t dev_cfg = {
            .dev_type = ESP_CODEC_DEV_TYPE_IN,
            .codec_if = s_codec_if,
            .data_if = s_data_if,
        };
        s_codec_handle = esp_codec_dev_new(&dev_cfg);
        ESP_RETURN_ON_FALSE(s_codec_handle != NULL, ESP_FAIL, TAG, "create es7210 codec handle failed");
    }

    if (s_state.initialized && (s_state.sample_rate_hz == sample_rate_hz)) {
        return ESP_OK;
    }
    if (s_state.initialized) {
        (void)esp_codec_dev_close(s_codec_handle);
        s_state.initialized = false;
    }

    esp_codec_dev_sample_info_t sample_cfg = {
        .bits_per_sample = 16,
        .channel = 2,
        .channel_mask = ES7210_SEL_MIC1 | ES7210_SEL_MIC2,
        .sample_rate = sample_rate_hz,
    };
    ESP_RETURN_ON_FALSE(esp_codec_dev_open(s_codec_handle, &sample_cfg) == ESP_CODEC_DEV_OK, ESP_FAIL, TAG, "open es7210 codec failed");
    ESP_RETURN_ON_FALSE(esp_codec_dev_set_in_gain(s_codec_handle, es7210_gain_to_db(s_state.mic_gain)) == ESP_CODEC_DEV_OK,
                        ESP_FAIL,
                        TAG,
                        "set es7210 mic gain failed");

    s_state.initialized = true;
    s_state.sample_rate_hz = sample_rate_hz;
    ESP_LOGI(TAG,
             "ES7210 initialized, channels=%u rate=%lu din=%d i2c=(%d,%d)",
             s_state.channel_count,
             (unsigned long)s_state.sample_rate_hz,
             board->i2s.din,
             board->i2c.i2c_sda,
             board->i2c.i2c_scl);
    return ESP_OK;
}

esp_err_t es7210_read(int16_t *buffer, size_t sample_count, size_t *samples_read)
{
    int bytes_requested;
    int read_status;

    ESP_RETURN_ON_FALSE(buffer != NULL, ESP_ERR_INVALID_ARG, TAG, "buffer is null");
    ESP_RETURN_ON_FALSE(sample_count > 0U, ESP_ERR_INVALID_ARG, TAG, "sample count is zero");
    ESP_RETURN_ON_FALSE(s_state.initialized && (s_codec_handle != NULL), ESP_ERR_INVALID_STATE, TAG, "es7210 not initialized");

    bytes_requested = (int)(sample_count * sizeof(int16_t));
    i2s_audio_duplex_lock();
    read_status = esp_codec_dev_read(s_codec_handle, buffer, bytes_requested);
    i2s_audio_duplex_unlock();
    if (read_status != ESP_CODEC_DEV_OK) {
        ESP_LOGW(TAG, "codec read status=%d", read_status);
        return ESP_FAIL;
    }

    if (samples_read != NULL) {
        *samples_read = sample_count;
    }
    return ESP_OK;
}

esp_err_t es7210_set_mic_gain(uint8_t gain)
{
    ESP_RETURN_ON_FALSE(gain <= 100U, ESP_ERR_INVALID_ARG, TAG, "gain out of range");
    ESP_RETURN_ON_FALSE(s_state.initialized, ESP_ERR_INVALID_STATE, TAG, "es7210 not initialized");
    ESP_RETURN_ON_FALSE(esp_codec_dev_set_in_gain(s_codec_handle, es7210_gain_to_db(gain)) == ESP_CODEC_DEV_OK,
                        ESP_FAIL,
                        TAG,
                        "update es7210 mic gain failed");
    s_state.mic_gain = gain;
    return ESP_OK;
}

const es7210_state_t *es7210_get_state(void)
{
    return &s_state;
}
