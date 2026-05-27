#pragma once

#include <stdbool.h>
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
    uint8_t volume;
    bool muted;
} es8311_state_t;

esp_err_t es8311_init(void);
esp_err_t es8311_set_sample_rate(uint32_t rate_hz);
esp_err_t es8311_set_mic_gain(uint8_t gain);
esp_err_t es8311_set_volume(uint8_t volume);
esp_err_t es8311_mute(bool enable);
const es8311_state_t *es8311_get_state(void);

#ifdef __cplusplus
}
#endif
