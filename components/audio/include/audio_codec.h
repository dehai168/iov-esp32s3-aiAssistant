#pragma once

#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t audio_encode_to_opus(const int16_t *pcm_buffer, size_t pcm_samples, uint8_t *opus_buffer, size_t opus_buffer_size, size_t *encoded_size);
esp_err_t audio_decode_from_opus(const uint8_t *opus_buffer, size_t opus_size, int16_t *pcm_buffer, size_t pcm_buffer_samples, size_t *decoded_samples);
esp_err_t audio_resample(const int16_t *input, size_t input_samples, int16_t *output, size_t output_samples, uint32_t in_rate, uint32_t out_rate, size_t *written_samples);

#ifdef __cplusplus
}
#endif
