#include "gif_player.h"

#include <string.h>

#include "esp_check.h"
#include "esp_timer.h"
#include "sdcard_driver.h"

static gif_player_state_t s_state;
static uint64_t s_last_frame_us;

static uint16_t gif_estimate_frame_count(const char *file_path)
{
    uint32_t hash = 0U;

    while ((file_path != NULL) && (*file_path != '\0')) {
        hash = (hash * 33U) ^ (uint8_t)(*file_path);
        ++file_path;
    }
    return (uint16_t)(10U + (hash % 14U));
}

esp_err_t gif_load(const char *file_path)
{
    ESP_RETURN_ON_FALSE(file_path != NULL, ESP_ERR_INVALID_ARG, "gif_player", "file path is null");

    memset(&s_state, 0, sizeof(s_state));
    strncpy(s_state.path, file_path, sizeof(s_state.path) - 1U);
    s_state.path[sizeof(s_state.path) - 1U] = '\0';
    s_state.file_present = sdcard_file_exists(file_path);
    s_state.frame_count = gif_estimate_frame_count(file_path);
    s_state.frame_interval_ms = 100U;
    s_state.current_frame = 0U;
    s_state.loaded = true;
    s_last_frame_us = esp_timer_get_time();
    return ESP_OK;
}

esp_err_t gif_play(void)
{
    ESP_RETURN_ON_FALSE(s_state.loaded, ESP_ERR_INVALID_STATE, "gif_player", "gif not loaded");
    s_state.playing = true;
    s_last_frame_us = esp_timer_get_time();
    return ESP_OK;
}

esp_err_t gif_pause(void)
{
    s_state.playing = false;
    return ESP_OK;
}

esp_err_t gif_resume(void)
{
    ESP_RETURN_ON_FALSE(s_state.loaded, ESP_ERR_INVALID_STATE, "gif_player", "gif not loaded");
    s_state.playing = true;
    s_last_frame_us = esp_timer_get_time();
    return ESP_OK;
}

esp_err_t gif_stop(void)
{
    s_state.playing = false;
    s_state.current_frame = 0U;
    return ESP_OK;
}

bool gif_tick(void)
{
    uint64_t now_us;

    if (!s_state.loaded || !s_state.playing || (s_state.frame_count == 0U)) {
        return false;
    }

    now_us = esp_timer_get_time();
    if ((now_us - s_last_frame_us) < ((uint64_t)s_state.frame_interval_ms * 1000ULL)) {
        return false;
    }

    s_last_frame_us = now_us;
    s_state.current_frame = (uint16_t)((s_state.current_frame + 1U) % s_state.frame_count);
    return true;
}

const gif_player_state_t *gif_get_state(void)
{
    return &s_state;
}
