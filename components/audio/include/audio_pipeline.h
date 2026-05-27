#pragma once

#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*audio_pipeline_encoded_callback_t)(const uint8_t *buffer, size_t len, void *user_ctx);

typedef enum {
    AUDIO_PIPELINE_STOPPED = 0,
    AUDIO_PIPELINE_RUNNING,
} audio_pipeline_state_t;

esp_err_t audio_pipeline_init(void);
esp_err_t audio_pipeline_start(void);
esp_err_t audio_pipeline_stop(void);
esp_err_t audio_pipeline_process(void);
esp_err_t audio_pipeline_set_encoded_callback(audio_pipeline_encoded_callback_t callback, void *user_ctx);
void audio_pipeline_hold_uplink(uint32_t frame_count);
audio_pipeline_state_t audio_pipeline_get_state(void);

#ifdef __cplusplus
}
#endif
