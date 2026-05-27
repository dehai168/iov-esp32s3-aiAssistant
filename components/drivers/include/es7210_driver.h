#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    bool initialized;
    bool bus_ready;
    uint32_t sample_rate_hz;
    uint8_t mic_gain;
    uint8_t channel_count;
} es7210_state_t;

esp_err_t es7210_init(uint32_t sample_rate_hz);
esp_err_t es7210_read(int16_t *buffer, size_t sample_count, size_t *samples_read);
esp_err_t es7210_set_mic_gain(uint8_t gain);
const es7210_state_t *es7210_get_state(void);

#ifdef __cplusplus
}
#endif
