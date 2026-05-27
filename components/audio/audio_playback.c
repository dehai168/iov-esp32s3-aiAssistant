#include "audio_playback.h"

#include <stdlib.h>

#include "config.h"
#include "es8311_driver.h"
#include "esp_check.h"
#include "esp_log.h"
#include "i2s_audio.h"

static const char *TAG = "audio_playback";
static bool s_playing;
static uint8_t s_volume = 70U;

esp_err_t audio_playback_start(void)
{
    ESP_RETURN_ON_ERROR(es8311_set_volume(s_volume), "audio_playback", "apply speaker volume failed");
    ESP_RETURN_ON_ERROR(es8311_mute(false), "audio_playback", "unmute codec failed");
    s_playing = true;
    return ESP_OK;
}

esp_err_t audio_playback_stop(void)
{
    (void)es8311_mute(true);
    s_playing = false;
    return ESP_OK;
}

esp_err_t audio_playback_write(const int16_t *buffer, size_t samples)
{
    size_t samples_written = 0U;
    ESP_RETURN_ON_FALSE(s_playing, ESP_ERR_INVALID_STATE, "audio_playback", "playback not started");
    return i2s_write_speaker_data(buffer, samples, &samples_written);
}

esp_err_t audio_playback_write_tts_pcm(const int16_t *buffer, size_t samples, uint32_t sample_rate_hz)
{
    const app_config_t *config = app_config_get_default();
    const uint32_t output_rate_hz = config->audio.sample_rate_hz;
    uint64_t phase = 0U;
    size_t output_frames;
    size_t output_samples;
    int16_t *stereo_buffer = NULL;
    size_t output_index;
    size_t samples_written = 0U;
    esp_err_t err;

    ESP_RETURN_ON_FALSE(s_playing, ESP_ERR_INVALID_STATE, TAG, "playback not started");
    ESP_RETURN_ON_FALSE(buffer != NULL, ESP_ERR_INVALID_ARG, TAG, "buffer is null");
    ESP_RETURN_ON_FALSE(samples > 0U, ESP_ERR_INVALID_ARG, TAG, "no samples to play");
    ESP_RETURN_ON_FALSE(sample_rate_hz >= 8000U, ESP_ERR_INVALID_ARG, TAG, "invalid source sample rate");
    ESP_RETURN_ON_FALSE(output_rate_hz >= 8000U, ESP_ERR_INVALID_STATE, TAG, "invalid output sample rate");

    output_frames = (size_t)(((uint64_t)samples * output_rate_hz + sample_rate_hz - 1U) / sample_rate_hz);
    output_samples = output_frames * 2U;
    stereo_buffer = (int16_t *)malloc(output_samples * sizeof(int16_t));
    ESP_RETURN_ON_FALSE(stereo_buffer != NULL, ESP_ERR_NO_MEM, TAG, "allocate playback buffer failed");

    for (output_index = 0U; output_index < output_frames; ++output_index) {
        size_t src_index = (size_t)(phase / output_rate_hz);
        int16_t sample;

        if (src_index >= samples) {
            src_index = samples - 1U;
        }
        sample = buffer[src_index];
        stereo_buffer[output_index * 2U] = sample;
        stereo_buffer[output_index * 2U + 1U] = sample;
        phase += sample_rate_hz;
    }

    err = i2s_write_speaker_data(stereo_buffer, output_samples, &samples_written);
    if (err != ESP_OK) {
        ESP_LOGW(TAG,
                 "tts playback write failed: %s src_rate=%lu mono_samples=%zu out_rate=%lu stereo_samples=%zu",
                 esp_err_to_name(err),
                 (unsigned long)sample_rate_hz,
                 samples,
                 (unsigned long)output_rate_hz,
                 output_samples);
    }

    free(stereo_buffer);
    return err;
}

esp_err_t audio_playback_set_volume(uint8_t level)
{
    ESP_RETURN_ON_FALSE(level <= 100U, ESP_ERR_INVALID_ARG, "audio_playback", "volume out of range");
    s_volume = level;
    if (s_playing) {
        ESP_RETURN_ON_ERROR(es8311_set_volume(level), "audio_playback", "update speaker volume failed");
    }
    return ESP_OK;
}

bool audio_is_playing(void)
{
    return s_playing;
}
