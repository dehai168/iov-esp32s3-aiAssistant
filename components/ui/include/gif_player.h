#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    bool loaded;
    bool playing;
    bool file_present;
    char path[128];
    uint16_t frame_count;
    uint16_t current_frame;
    uint16_t frame_interval_ms;
} gif_player_state_t;

esp_err_t gif_load(const char *file_path);
esp_err_t gif_play(void);
esp_err_t gif_pause(void);
esp_err_t gif_resume(void);
esp_err_t gif_stop(void);
bool gif_tick(void);
const gif_player_state_t *gif_get_state(void);

#ifdef __cplusplus
}
#endif
