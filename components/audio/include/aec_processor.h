#pragma once

#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t aec_init(uint32_t sample_rate_hz);
esp_err_t aec_process(const int16_t *mic_buffer, const int16_t *speaker_reference, int16_t *output, size_t samples);
esp_err_t aec_set_aggressiveness(uint8_t level);

#ifdef __cplusplus
}
#endif
