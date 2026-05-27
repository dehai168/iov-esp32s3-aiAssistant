#include "i2s_audio.h"

#include <string.h>

#include "board_config.h"
#include "driver/i2s_common.h"
#include "driver/i2s_std.h"
#include "driver_common.h"
#include "esp_check.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

static const char *TAG = "i2s_audio";
static i2s_chan_handle_t s_tx_handle;
static i2s_chan_handle_t s_rx_handle;
static SemaphoreHandle_t s_duplex_mutex;
static i2s_audio_state_t s_state = {
    .mic_ready = false,
    .speaker_ready = false,
    .tx_channel_ready = false,
    .rx_channel_ready = false,
    .mic_sample_rate_hz = 16000U,
    .speaker_sample_rate_hz = 16000U,
    .dma_buffer_size = 320U,
    .mic_slot_count = 2U,
};

static esp_err_t i2s_audio_init_duplex_lock(void)
{
    if (s_duplex_mutex != NULL) {
        return ESP_OK;
    }
    s_duplex_mutex = xSemaphoreCreateMutex();
    ESP_RETURN_ON_FALSE(s_duplex_mutex != NULL, ESP_ERR_NO_MEM, TAG, "create duplex mutex failed");
    return ESP_OK;
}

void i2s_audio_duplex_lock(void)
{
    if (s_duplex_mutex != NULL) {
        (void)xSemaphoreTake(s_duplex_mutex, portMAX_DELAY);
    }
}

void i2s_audio_duplex_unlock(void)
{
    if (s_duplex_mutex != NULL) {
        (void)xSemaphoreGive(s_duplex_mutex);
    }
}

i2s_chan_handle_t i2s_audio_get_tx_handle(void)
{
    return s_tx_handle;
}

esp_err_t i2s_mic_init(uint32_t sample_rate_hz)
{
    const board_config_t *board = board_config_get();
    const int required_pins[] = {
        board->i2s.mclk,
        board->i2s.bclk,
        board->i2s.ws,
        board->i2s.din,
    };
    ESP_RETURN_ON_FALSE(sample_rate_hz >= 8000U, ESP_ERR_INVALID_ARG, "i2s_audio", "invalid sample rate");
    ESP_RETURN_ON_ERROR(board_require_pins(TAG, required_pins, sizeof(required_pins) / sizeof(required_pins[0])), TAG, "i2s mic pins not ready");

    if (s_state.mic_ready && (s_state.mic_sample_rate_hz == sample_rate_hz)) {
        return ESP_OK;
    }

    if (s_rx_handle == NULL) {
        i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
        chan_cfg.auto_clear = true;
        ESP_RETURN_ON_ERROR(i2s_new_channel(&chan_cfg, NULL, &s_rx_handle), TAG, "create i2s rx channel failed");
        s_state.rx_channel_ready = true;
    }

    i2s_std_config_t std_cfg = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(sample_rate_hz),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO),
        .gpio_cfg = {
            .mclk = board->i2s.mclk,
            .bclk = board->i2s.bclk,
            .ws = board->i2s.ws,
            .dout = I2S_GPIO_UNUSED,
            .din = board->i2s.din,
        },
    };
    std_cfg.clk_cfg.mclk_multiple = I2S_MCLK_MULTIPLE_256;

    ESP_RETURN_ON_ERROR(i2s_channel_init_std_mode(s_rx_handle, &std_cfg), TAG, "init i2s rx std mode failed");
    ESP_RETURN_ON_ERROR(i2s_channel_enable(s_rx_handle), TAG, "enable i2s rx failed");
    s_state.mic_sample_rate_hz = sample_rate_hz;
    s_state.mic_slot_count = 2U;
    s_state.mic_ready = true;
    ESP_LOGI(TAG,
             "I2S mic init (std stereo), rate=%lu mclk=%d bclk=%d ws=%d din=%d ch=%u",
             (unsigned long)sample_rate_hz,
             board->i2s.mclk,
             board->i2s.bclk,
             board->i2s.ws,
             board->i2s.din,
             (unsigned)s_state.mic_slot_count);
    return ESP_OK;
}

esp_err_t i2s_speaker_init(uint32_t sample_rate_hz)
{
    const board_config_t *board = board_config_get();
    const int required_pins[] = {
        board->i2s.mclk,
        board->i2s.bclk,
        board->i2s.ws,
        board->i2s.dout,
    };
    ESP_RETURN_ON_FALSE(sample_rate_hz >= 8000U, ESP_ERR_INVALID_ARG, "i2s_audio", "invalid sample rate");
    ESP_RETURN_ON_ERROR(board_require_pins(TAG, required_pins, sizeof(required_pins) / sizeof(required_pins[0])), TAG, "i2s speaker pins not ready");

    if (s_state.speaker_ready && (s_state.speaker_sample_rate_hz == sample_rate_hz)) {
        return ESP_OK;
    }

    if (s_tx_handle == NULL) {
        i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
        chan_cfg.auto_clear = true;
        ESP_RETURN_ON_ERROR(i2s_new_channel(&chan_cfg, &s_tx_handle, NULL), TAG, "create i2s tx channel failed");
        s_state.tx_channel_ready = true;
    }

    i2s_std_config_t std_cfg = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(sample_rate_hz),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO),
        .gpio_cfg = {
            .mclk = board->i2s.mclk,
            .bclk = board->i2s.bclk,
            .ws = board->i2s.ws,
            .dout = board->i2s.dout,
            .din = I2S_GPIO_UNUSED,
        },
    };
    std_cfg.clk_cfg.mclk_multiple = I2S_MCLK_MULTIPLE_256;

    ESP_RETURN_ON_ERROR(i2s_channel_init_std_mode(s_tx_handle, &std_cfg), TAG, "init i2s tx std mode failed");
    ESP_RETURN_ON_ERROR(i2s_channel_enable(s_tx_handle), TAG, "enable i2s tx failed");
    s_state.speaker_sample_rate_hz = sample_rate_hz;
    s_state.speaker_ready = true;
    ESP_LOGI(TAG,
             "I2S speaker init, rate=%lu mclk=%d bclk=%d ws=%d dout=%d",
             (unsigned long)sample_rate_hz,
             board->i2s.mclk,
             board->i2s.bclk,
             board->i2s.ws,
             board->i2s.dout);
    return ESP_OK;
}

esp_err_t i2s_speaker_reconfigure(uint32_t sample_rate_hz)
{
    if (s_tx_handle != NULL && s_state.speaker_ready) {
        (void)i2s_channel_disable(s_tx_handle);
        s_state.speaker_ready = false;
    }
    return i2s_speaker_init(sample_rate_hz);
}

esp_err_t i2s_audio_setup_duplex(uint32_t sample_rate_hz)
{
    const board_config_t *board = board_config_get();
    i2s_std_config_t std_cfg = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(sample_rate_hz),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO),
        .gpio_cfg = {
            .mclk = board->i2s.mclk,
            .bclk = board->i2s.bclk,
            .ws = board->i2s.ws,
            .dout = board->i2s.dout,
            .din = board->i2s.din,
        },
    };
    std_cfg.clk_cfg.mclk_multiple = I2S_MCLK_MULTIPLE_256;

    if ((s_tx_handle == NULL) && (s_rx_handle == NULL)) {
        i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
        chan_cfg.auto_clear = true;
        ESP_RETURN_ON_ERROR(i2s_new_channel(&chan_cfg, &s_tx_handle, &s_rx_handle), TAG, "create duplex channels failed");
        s_state.tx_channel_ready = true;
        s_state.rx_channel_ready = true;
    }

    if (s_rx_handle != NULL) {
        if (s_state.mic_ready) {
            (void)i2s_channel_disable(s_rx_handle);
        }
        std_cfg.gpio_cfg.dout = I2S_GPIO_UNUSED;
        std_cfg.gpio_cfg.din = board->i2s.din;
        ESP_RETURN_ON_ERROR(i2s_channel_init_std_mode(s_rx_handle, &std_cfg), TAG, "init rx std failed");
        ESP_RETURN_ON_ERROR(i2s_channel_enable(s_rx_handle), TAG, "enable rx failed");
        s_state.mic_ready = true;
        s_state.mic_sample_rate_hz = sample_rate_hz;
        s_state.mic_slot_count = 2U;
    }

    if (s_tx_handle != NULL) {
        if (s_state.speaker_ready) {
            (void)i2s_channel_disable(s_tx_handle);
        }
        std_cfg.gpio_cfg.dout = board->i2s.dout;
        std_cfg.gpio_cfg.din = I2S_GPIO_UNUSED;
        ESP_RETURN_ON_ERROR(i2s_channel_init_std_mode(s_tx_handle, &std_cfg), TAG, "init tx std failed");
        ESP_RETURN_ON_ERROR(i2s_channel_enable(s_tx_handle), TAG, "enable tx failed");
        s_state.speaker_ready = true;
        s_state.speaker_sample_rate_hz = sample_rate_hz;
    }

    ESP_RETURN_ON_ERROR(i2s_audio_init_duplex_lock(), TAG, "duplex lock init failed");
    ESP_LOGI(TAG, "duplex audio ready at %lu Hz (std rx + std tx)", (unsigned long)sample_rate_hz);
    return ESP_OK;
}

esp_err_t i2s_read_mic_data(int16_t *buffer, size_t samples, size_t *samples_read)
{
    size_t bytes_read = 0U;
    esp_err_t err;

    ESP_RETURN_ON_FALSE(s_state.mic_ready, ESP_ERR_INVALID_STATE, "i2s_audio", "mic not ready");
    ESP_RETURN_ON_FALSE(buffer != NULL, ESP_ERR_INVALID_ARG, "i2s_audio", "buffer is null");

    i2s_audio_duplex_lock();
    err = i2s_channel_read(s_rx_handle, buffer, samples * sizeof(int16_t), &bytes_read, 100);
    i2s_audio_duplex_unlock();
    ESP_RETURN_ON_ERROR(err, TAG, "i2s read failed");
    if (samples_read != NULL) {
        *samples_read = bytes_read / sizeof(int16_t);
    }
    return ESP_OK;
}

esp_err_t i2s_write_speaker_data(const int16_t *buffer, size_t samples, size_t *samples_written)
{
    size_t bytes_written = 0U;
    size_t bytes_to_write = samples * sizeof(int16_t);
    esp_err_t err = ESP_OK;

    ESP_RETURN_ON_FALSE(s_state.speaker_ready, ESP_ERR_INVALID_STATE, "i2s_audio", "speaker not ready");
    ESP_RETURN_ON_FALSE(buffer != NULL, ESP_ERR_INVALID_ARG, "i2s_audio", "buffer is null");

    i2s_audio_duplex_lock();
    err = i2s_channel_write(s_tx_handle, buffer, bytes_to_write, &bytes_written, 100);
    i2s_audio_duplex_unlock();
    ESP_RETURN_ON_ERROR(err, TAG, "i2s write failed");
    if (samples_written != NULL) {
        *samples_written = bytes_written / sizeof(int16_t);
    }
    return ESP_OK;
}

const i2s_audio_state_t *i2s_audio_get_state(void)
{
    return &s_state;
}

i2s_chan_handle_t i2s_audio_get_rx_handle(void)
{
    return s_rx_handle;
}
