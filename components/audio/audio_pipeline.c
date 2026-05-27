#include "audio_pipeline.h"

#include <stdio.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <errno.h>
#include <limits.h>
#include "config.h"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "aec_processor.h"
#include "audio_capture.h"
#include "audio_codec.h"
#include "audio_playback.h"
#include "es7210_driver.h"
#include "es8311_driver.h"
#include "sdcard_driver.h"

/* 16 kHz mono PCM, 20 ms per frame (320 samples) for ASR uplink. */
enum {
    AUDIO_PIPELINE_CAPTURE_RATE_HZ = 16000,
    AUDIO_PIPELINE_OUTPUT_RATE_HZ = 16000,
    AUDIO_PIPELINE_FRAME_SAMPLES_CAPTURE_MONO = 320,
    AUDIO_PIPELINE_FRAME_SAMPLES_MONO = 320,
    AUDIO_PIPELINE_CAPTURE_CHANNELS = 2U,
    AUDIO_PIPELINE_FRAME_SAMPLES_STEREO = AUDIO_PIPELINE_FRAME_SAMPLES_CAPTURE_MONO * AUDIO_PIPELINE_CAPTURE_CHANNELS,
    AUDIO_PIPELINE_FRAME_INTERVAL_US = 20000,
    AUDIO_PIPELINE_DEBUG_WAV_MAX_BYTES = 16000U * 2U * 45U,
    AUDIO_PIPELINE_UPLINK_GAIN = 4,
};

static const char *TAG = "audio_pipeline";
static char s_debug_wav_path[96];
static audio_pipeline_state_t s_state = AUDIO_PIPELINE_STOPPED;
static audio_pipeline_encoded_callback_t s_encoded_callback;
static void *s_encoded_callback_ctx;
static int16_t s_pending_input[AUDIO_PIPELINE_FRAME_SAMPLES_STEREO];
static int16_t s_input_buffer[AUDIO_PIPELINE_FRAME_SAMPLES_STEREO];
static int16_t s_mono_buffer_capture[AUDIO_PIPELINE_FRAME_SAMPLES_CAPTURE_MONO];
static int16_t s_processed_capture_buffer[AUDIO_PIPELINE_FRAME_SAMPLES_CAPTURE_MONO];
static int16_t s_mono_buffer[AUDIO_PIPELINE_FRAME_SAMPLES_MONO];
static int16_t s_processed_buffer[AUDIO_PIPELINE_FRAME_SAMPLES_MONO];
static uint8_t s_encoded_buffer[AUDIO_PIPELINE_FRAME_SAMPLES_MONO * sizeof(int16_t)];
static size_t s_pending_samples;
static uint64_t s_next_emit_us;
static bool s_emit_clock_started;
static uint32_t s_frame_counter;
static FILE *s_debug_wav;
static size_t s_debug_wav_bytes;
static bool s_debug_wav_limit_logged;

typedef struct {
    char riff[4];
    uint32_t chunk_size;
    char wave[4];
    char fmt[4];
    uint32_t subchunk1_size;
    uint16_t audio_format;
    uint16_t num_channels;
    uint32_t sample_rate;
    uint32_t byte_rate;
    uint16_t block_align;
    uint16_t bits_per_sample;
    char data[4];
    uint32_t subchunk2_size;
} wav_header_t;

static void audio_pipeline_update_debug_wav_header(void)
{
    wav_header_t header = {
        .riff = {'R', 'I', 'F', 'F'},
        .chunk_size = (uint32_t)(36U + s_debug_wav_bytes),
        .wave = {'W', 'A', 'V', 'E'},
        .fmt = {'f', 'm', 't', ' '},
        .subchunk1_size = 16U,
        .audio_format = 1U,
        .num_channels = 1U,
        .sample_rate = AUDIO_PIPELINE_OUTPUT_RATE_HZ,
        .byte_rate = AUDIO_PIPELINE_OUTPUT_RATE_HZ * 2U,
        .block_align = 2U,
        .bits_per_sample = 16U,
        .data = {'d', 'a', 't', 'a'},
        .subchunk2_size = (uint32_t)s_debug_wav_bytes,
    };

    if (s_debug_wav == NULL) {
        return;
    }
    (void)fseek(s_debug_wav, 0L, SEEK_SET);
    (void)fwrite(&header, sizeof(header), 1U, s_debug_wav);
    (void)fflush(s_debug_wav);
    (void)fseek(s_debug_wav, 0L, SEEK_END);
}

static void audio_pipeline_sync_debug_wav(void)
{
    if ((s_debug_wav == NULL) || (s_debug_wav_path[0] == '\0')) {
        return;
    }

    audio_pipeline_update_debug_wav_header();
    (void)fclose(s_debug_wav);
    s_debug_wav = fopen(s_debug_wav_path, "rb+");
    if (s_debug_wav == NULL) {
        ESP_LOGW(TAG, "debug wav sync reopen failed for %s (errno=%d)", s_debug_wav_path, errno);
        return;
    }
    (void)fseek(s_debug_wav, 0L, SEEK_END);
}

static void audio_pipeline_close_debug_wav(void)
{
    if (s_debug_wav == NULL) {
        return;
    }
    audio_pipeline_update_debug_wav_header();
    (void)fclose(s_debug_wav);
    ESP_LOGI(TAG, "saved uplink debug wav: %s (%zu bytes pcm)", s_debug_wav_path, s_debug_wav_bytes);
    s_debug_wav = NULL;
    s_debug_wav_bytes = 0U;
    s_debug_wav_limit_logged = false;
}

static void audio_pipeline_open_debug_wav(void)
{
    const sdcard_state_t *sd_state = sdcard_get_state();
    wav_header_t empty_header = {0};
    int path_len = 0;
    esp_err_t err;

    audio_pipeline_close_debug_wav();
    if ((sd_state == NULL) || !sd_state->mounted) {
        err = sdcard_init();
        sd_state = sdcard_get_state();
        if ((err != ESP_OK) || (sd_state == NULL) || !sd_state->mounted) {
            ESP_LOGW(TAG, "debug wav disabled, sdcard not mounted (init=%s)", esp_err_to_name(err));
            return;
        }
        ESP_LOGI(TAG, "debug wav mount retry succeeded at %s", sd_state->mount_point);
    }
    path_len = snprintf(s_debug_wav_path,
                        sizeof(s_debug_wav_path),
                        "%s/%s",
                        sd_state->mount_point,
                        "UPLINK.WAV");
    if ((path_len <= 0) || ((size_t)path_len >= sizeof(s_debug_wav_path))) {
        ESP_LOGW(TAG, "debug wav disabled, path truncated for mount point %s", sd_state->mount_point);
        s_debug_wav_path[0] = '\0';
        return;
    }

    s_debug_wav = fopen(s_debug_wav_path, "wb+");
    if (s_debug_wav == NULL) {
        ESP_LOGW(TAG,
                 "debug wav disabled, unable to open %s (errno=%d)",
                 s_debug_wav_path,
                 errno);
        return;
    }
    if (fwrite(&empty_header, sizeof(empty_header), 1U, s_debug_wav) != 1U) {
        ESP_LOGW(TAG, "debug wav disabled, unable to write header placeholder");
        (void)fclose(s_debug_wav);
        s_debug_wav = NULL;
        return;
    }
    s_debug_wav_bytes = 0U;
    s_debug_wav_limit_logged = false;
    audio_pipeline_update_debug_wav_header();
    ESP_LOGI(TAG, "recording uplink debug wav to %s", s_debug_wav_path);
}

static void audio_pipeline_write_debug_wav(const uint8_t *pcm_bytes, size_t pcm_size)
{
    if ((s_debug_wav == NULL) || (pcm_bytes == NULL) || (pcm_size == 0U)) {
        return;
    }
    if (s_debug_wav_bytes >= AUDIO_PIPELINE_DEBUG_WAV_MAX_BYTES) {
        if (!s_debug_wav_limit_logged) {
            ESP_LOGW(TAG, "debug wav reached cap at %zu bytes", s_debug_wav_bytes);
            s_debug_wav_limit_logged = true;
        }
        return;
    }

    size_t bytes_to_write = pcm_size;
    if ((s_debug_wav_bytes + bytes_to_write) > AUDIO_PIPELINE_DEBUG_WAV_MAX_BYTES) {
        bytes_to_write = AUDIO_PIPELINE_DEBUG_WAV_MAX_BYTES - s_debug_wav_bytes;
    }
    if (bytes_to_write == 0U) {
        return;
    }
    if (fwrite(pcm_bytes, bytes_to_write, 1U, s_debug_wav) == 1U) {
        s_debug_wav_bytes += bytes_to_write;
        audio_pipeline_sync_debug_wav();
    }
}

static void audio_pipeline_apply_uplink_gain(int16_t *samples, size_t sample_count)
{
    if (samples == NULL) {
        return;
    }

    for (size_t i = 0; i < sample_count; ++i) {
        int32_t amplified = (int32_t)samples[i] * AUDIO_PIPELINE_UPLINK_GAIN;
        if (amplified > INT16_MAX) {
            amplified = INT16_MAX;
        } else if (amplified < INT16_MIN) {
            amplified = INT16_MIN;
        }
        samples[i] = (int16_t)amplified;
    }
}

static size_t audio_downmix_stereo_to_mono(const int16_t *input, size_t input_samples, int16_t *output, size_t output_capacity)
{
    size_t frames = input_samples / AUDIO_PIPELINE_CAPTURE_CHANNELS;

    if (frames > output_capacity) {
        frames = output_capacity;
    }

    /* ES7210 MIC1+MIC2: pick the louder channel in case one mic path is unused. */
    for (size_t i = 0; i < frames; ++i) {
        size_t base = i * AUDIO_PIPELINE_CAPTURE_CHANNELS;
        int32_t left = input[base];
        int32_t right = input[base + 1U];
        int32_t left_abs = (left < 0) ? -left : left;
        int32_t right_abs = (right < 0) ? -right : right;

        output[i] = (left_abs >= right_abs) ? (int16_t)left : (int16_t)right;
    }

    ++s_frame_counter;
    if ((s_frame_counter <= 4U) || ((s_frame_counter % 200U) == 0U)) {
        ESP_LOGI(TAG, "uplink stereo->mono frame=%lu samples=%zu", (unsigned long)s_frame_counter, frames);
    }
    return frames;
}

esp_err_t audio_pipeline_init(void)
{
    const app_config_t *config = app_config_get_default();

    ESP_RETURN_ON_ERROR(aec_init(config->audio.sample_rate_hz), "audio_pipeline", "aec init failed");
    ESP_RETURN_ON_ERROR(es8311_set_sample_rate(config->audio.sample_rate_hz), "audio_pipeline", "set codec sample rate failed");
    ESP_RETURN_ON_ERROR(es8311_set_mic_gain(config->audio.mic_gain), "audio_pipeline", "set codec mic gain failed");
    ESP_RETURN_ON_ERROR(es7210_set_mic_gain(config->audio.mic_gain), "audio_pipeline", "set es7210 mic gain failed");
    ESP_RETURN_ON_ERROR(audio_playback_set_volume(config->audio.speaker_volume), "audio_pipeline", "set playback volume failed");
    return ESP_OK;
}

esp_err_t audio_pipeline_start(void)
{
    s_pending_samples = 0U;
    s_next_emit_us = 0U;
    s_emit_clock_started = false;
    s_frame_counter = 0U;
    memset(s_pending_input, 0, sizeof(s_pending_input));
    audio_pipeline_open_debug_wav();
    s_state = AUDIO_PIPELINE_RUNNING;
    return audio_capture_start(AUDIO_PIPELINE_CAPTURE_RATE_HZ, NULL, NULL);
}

esp_err_t audio_pipeline_stop(void)
{
    s_pending_samples = 0U;
    s_next_emit_us = 0U;
    s_emit_clock_started = false;
    s_frame_counter = 0U;
    audio_pipeline_close_debug_wav();
    s_state = AUDIO_PIPELINE_STOPPED;
    return audio_capture_stop();
}

esp_err_t audio_pipeline_process(void)
{
    size_t samples_read = 0U;
    size_t capture_mono_samples = 0U;
    size_t mono_samples = 0U;
    size_t encoded_size = 0U;
    uint64_t raw_abs_sum = 0U;
    uint64_t abs_sum = 0U;
    uint32_t raw_avg_abs = 0U;
    uint32_t avg_abs = 0U;
    esp_err_t err;

    if (s_state != AUDIO_PIPELINE_RUNNING) {
        return ESP_ERR_INVALID_STATE;
    }

    ESP_RETURN_ON_ERROR(audio_get_buffer(s_input_buffer, AUDIO_PIPELINE_FRAME_SAMPLES_STEREO, &samples_read), "audio_pipeline", "capture frame failed");
    if (samples_read == 0U) {
        return ESP_OK;
    }

    size_t samples_to_append = samples_read;
    if ((s_pending_samples + samples_to_append) > AUDIO_PIPELINE_FRAME_SAMPLES_STEREO) {
        samples_to_append = AUDIO_PIPELINE_FRAME_SAMPLES_STEREO - s_pending_samples;
    }
    if (samples_to_append > 0U) {
        memcpy(&s_pending_input[s_pending_samples], s_input_buffer, samples_to_append * sizeof(int16_t));
        s_pending_samples += samples_to_append;
    }

    if (s_pending_samples < AUDIO_PIPELINE_FRAME_SAMPLES_STEREO) {
        return ESP_OK;
    }

    uint64_t now_us = esp_timer_get_time();
    if (!s_emit_clock_started) {
        s_next_emit_us = now_us + AUDIO_PIPELINE_FRAME_INTERVAL_US;
        s_emit_clock_started = true;
        return ESP_OK;
    }
    if (now_us < s_next_emit_us) {
        return ESP_OK;
    }

    capture_mono_samples = audio_downmix_stereo_to_mono(s_pending_input,
                                                        AUDIO_PIPELINE_FRAME_SAMPLES_STEREO,
                                                        s_mono_buffer_capture,
                                                        sizeof(s_mono_buffer_capture) / sizeof(s_mono_buffer_capture[0]));
    mono_samples = capture_mono_samples;
    if (mono_samples > sizeof(s_processed_buffer) / sizeof(s_processed_buffer[0])) {
        mono_samples = sizeof(s_processed_buffer) / sizeof(s_processed_buffer[0]);
    }
    memcpy(s_processed_capture_buffer, s_mono_buffer_capture, mono_samples * sizeof(int16_t));
    ESP_RETURN_ON_ERROR(aec_process(s_processed_capture_buffer,
                                    NULL,
                                    s_processed_buffer,
                                    mono_samples),
                        "audio_pipeline",
                        "aec process failed");
    audio_pipeline_apply_uplink_gain(s_processed_buffer, mono_samples);

    err = audio_encode_to_opus(s_processed_buffer, mono_samples, s_encoded_buffer, sizeof(s_encoded_buffer), &encoded_size);
    ESP_RETURN_ON_ERROR(err, "audio_pipeline", "encode frame failed");
    audio_pipeline_write_debug_wav(s_encoded_buffer, encoded_size);

    if ((s_encoded_callback != NULL) && (encoded_size > 0U)) {
        s_encoded_callback(s_encoded_buffer, encoded_size, s_encoded_callback_ctx);
    }
    if ((s_frame_counter <= 8U) || ((s_frame_counter % 100U) == 0U)) {
        for (size_t i = 0; i < mono_samples; ++i) {
            int32_t raw_sample = s_mono_buffer_capture[i];
            if (raw_sample < 0) {
                raw_sample = -raw_sample;
            }
            raw_abs_sum += (uint32_t)raw_sample;

            int32_t sample = s_processed_buffer[i];
            if (sample < 0) {
                sample = -sample;
            }
            abs_sum += (uint32_t)sample;
        }
        raw_avg_abs = (mono_samples > 0U) ? (uint32_t)(raw_abs_sum / mono_samples) : 0U;
        avg_abs = (mono_samples > 0U) ? (uint32_t)(abs_sum / mono_samples) : 0U;
        ESP_LOGI(TAG,
                 "uplink frame=%lu mono_samples=%zu pcm_bytes=%zu raw_abs=%lu tx_abs=%lu",
                 (unsigned long)s_frame_counter,
                 mono_samples,
                 encoded_size,
                 (unsigned long)raw_avg_abs,
                 (unsigned long)avg_abs);
    }
    s_pending_samples = 0U;
    s_next_emit_us += AUDIO_PIPELINE_FRAME_INTERVAL_US;
    if (s_next_emit_us < now_us) {
        s_next_emit_us = now_us + AUDIO_PIPELINE_FRAME_INTERVAL_US;
    }
    return ESP_OK;
}

esp_err_t audio_pipeline_set_encoded_callback(audio_pipeline_encoded_callback_t callback, void *user_ctx)
{
    s_encoded_callback = callback;
    s_encoded_callback_ctx = user_ctx;
    return ESP_OK;
}

void audio_pipeline_hold_uplink(uint32_t frame_count)
{
    (void)frame_count;
}

audio_pipeline_state_t audio_pipeline_get_state(void)
{
    return s_state;
}
