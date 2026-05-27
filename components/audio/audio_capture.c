#include "audio_capture.h"

#include <limits.h>

#include "es7210_driver.h"
#include "event_bus.h"
#include "event_types.h"
#include "esp_check.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "i2s_audio.h"

static const char *TAG = "audio_capture";

static audio_capture_state_t s_state;
static audio_capture_callback_t s_callback;
static void *s_callback_ctx;
static uint8_t s_level_event_payload;
static uint32_t s_last_level_publish_ms;

static uint8_t audio_calculate_level_percent(const int16_t *buffer, size_t samples)
{
    int32_t peak = 0;

    if ((buffer == NULL) || (samples == 0U)) {
        return 0U;
    }

    for (size_t i = 0; i < samples; ++i) {
        int32_t sample = buffer[i];
        if (sample < 0) {
            sample = -sample;
            if (sample < 0) {
                sample = INT16_MAX;
            }
        }
        if (sample > peak) {
            peak = sample;
        }
    }

    if (peak <= 0) {
        return 0U;
    }
    if (peak >= INT16_MAX) {
        return 100U;
    }
    return (uint8_t)((peak * 100) / INT16_MAX);
}

esp_err_t audio_capture_start(uint32_t sample_rate_hz, audio_capture_callback_t callback, void *user_ctx)
{
    esp_err_t err;
    const i2s_audio_state_t *i2s_state = i2s_audio_get_state();

    if (s_state.running && (s_state.sample_rate_hz == sample_rate_hz)) {
        s_callback = callback;
        s_callback_ctx = user_ctx;
        return ESP_OK;
    }

    if ((i2s_state == NULL) || !i2s_state->mic_ready || (i2s_state->mic_sample_rate_hz != sample_rate_hz)) {
        err = i2s_mic_init(sample_rate_hz);
        ESP_RETURN_ON_ERROR(err, "audio_capture", "i2s mic init failed");
    }

    s_state.running = true;
    s_state.sample_rate_hz = sample_rate_hz;
    s_state.level_percent = 0U;
    s_callback = callback;
    s_callback_ctx = user_ctx;

    app_event_t event = {
        .id = APP_EVENT_AUDIO_CAPTURE_STARTED,
    };
    (void)event_bus_publish(&event, 0U);
    return ESP_OK;
}

esp_err_t audio_capture_stop(void)
{
    s_state.running = false;
    app_event_t event = {
        .id = APP_EVENT_AUDIO_CAPTURE_STOPPED,
    };
    (void)event_bus_publish(&event, 0U);
    return ESP_OK;
}

esp_err_t audio_get_buffer(int16_t *buffer, size_t samples, size_t *samples_read)
{
    esp_err_t err;
    size_t read_count = 0U;

    ESP_RETURN_ON_FALSE(buffer != NULL, ESP_ERR_INVALID_ARG, "audio_capture", "buffer is null");
    ESP_RETURN_ON_FALSE(s_state.running, ESP_ERR_INVALID_STATE, "audio_capture", "capture not running");
    ESP_RETURN_ON_FALSE(samples > 0U, ESP_ERR_INVALID_SIZE, "audio_capture", "sample count is zero");

    const es7210_state_t *es7210 = es7210_get_state();
    if ((es7210 != NULL) && es7210->initialized) {
        err = es7210_read(buffer, samples, &read_count);
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "es7210 read failed (%s), falling back to i2s", esp_err_to_name(err));
            err = i2s_read_mic_data(buffer, samples, &read_count);
        }
    } else {
        err = i2s_read_mic_data(buffer, samples, &read_count);
    }
    ESP_RETURN_ON_ERROR(err, TAG, "mic capture read failed");

    s_state.level_percent = audio_calculate_level_percent(buffer, read_count);
    if (samples_read != NULL) {
        *samples_read = read_count;
    }

    if (s_callback != NULL) {
        s_callback(buffer, read_count, s_callback_ctx);
    }

    uint32_t now_ms = (uint32_t)(xTaskGetTickCount() * portTICK_PERIOD_MS);
    int level_delta = (int)s_state.level_percent - (int)s_level_event_payload;
    if (level_delta < 0) {
        level_delta = -level_delta;
    }
    if ((now_ms - s_last_level_publish_ms) >= 200U || (uint32_t)level_delta >= 5U) {
        s_level_event_payload = s_state.level_percent;
        s_last_level_publish_ms = now_ms;
        app_event_t event = {
            .id = APP_EVENT_AUDIO_LEVEL_UPDATED,
            .payload = &s_level_event_payload,
            .payload_size = sizeof(s_level_event_payload),
        };
        (void)event_bus_publish(&event, 0U);
    }
    return ESP_OK;
}

uint8_t audio_get_level(void)
{
    return s_state.level_percent;
}

bool audio_is_silent(void)
{
    return s_state.level_percent < 10U;
}

const audio_capture_state_t *audio_capture_get_state(void)
{
    return &s_state;
}
