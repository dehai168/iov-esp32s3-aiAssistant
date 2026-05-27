#pragma once

#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t process_ai_response(const char *text);
esp_err_t tts_synthesize(const char *text, uint8_t *audio_buffer, size_t audio_buffer_size, size_t *audio_size);
esp_err_t tts_play_audio(const uint8_t *audio_data, size_t audio_size);

#ifdef __cplusplus
}
#endif
