#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t audio_playback_start(void);
esp_err_t audio_playback_stop(void);
esp_err_t audio_playback_write(const int16_t *buffer, size_t samples);
esp_err_t audio_playback_write_tts_pcm(const int16_t *buffer, size_t samples, uint32_t sample_rate_hz);
esp_err_t audio_playback_set_volume(uint8_t level);
bool audio_is_playing(void);

#ifdef __cplusplus
}
#endif
