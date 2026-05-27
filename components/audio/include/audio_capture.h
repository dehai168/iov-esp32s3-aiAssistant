#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*audio_capture_callback_t)(const int16_t *buffer, size_t samples, void *user_ctx);

typedef struct {
    bool running;
    uint32_t sample_rate_hz;
    uint8_t level_percent;
} audio_capture_state_t;

esp_err_t audio_capture_start(uint32_t sample_rate_hz, audio_capture_callback_t callback, void *user_ctx);
esp_err_t audio_capture_stop(void);
esp_err_t audio_get_buffer(int16_t *buffer, size_t samples, size_t *samples_read);
uint8_t audio_get_level(void);
bool audio_is_silent(void);
const audio_capture_state_t *audio_capture_get_state(void);

#ifdef __cplusplus
}
#endif
