#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "driver/i2s_common.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    bool mic_ready;
    bool speaker_ready;
    bool tx_channel_ready;
    bool rx_channel_ready;
    uint32_t mic_sample_rate_hz;
    uint32_t speaker_sample_rate_hz;
    size_t dma_buffer_size;
    size_t mic_slot_count;
} i2s_audio_state_t;

esp_err_t i2s_mic_init(uint32_t sample_rate_hz);
esp_err_t i2s_speaker_init(uint32_t sample_rate_hz);
esp_err_t i2s_speaker_reconfigure(uint32_t sample_rate_hz);
esp_err_t i2s_audio_setup_duplex(uint32_t sample_rate_hz);
esp_err_t i2s_read_mic_data(int16_t *buffer, size_t samples, size_t *samples_read);
esp_err_t i2s_write_speaker_data(const int16_t *buffer, size_t samples, size_t *samples_written);
const i2s_audio_state_t *i2s_audio_get_state(void);
i2s_chan_handle_t i2s_audio_get_rx_handle(void);
i2s_chan_handle_t i2s_audio_get_tx_handle(void);
void i2s_audio_duplex_lock(void);
void i2s_audio_duplex_unlock(void);

#ifdef __cplusplus
}
#endif
