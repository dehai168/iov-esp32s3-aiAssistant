#include "aec_processor.h"

#include <limits.h>

#include "esp_check.h"

static uint8_t s_level;
static uint32_t s_rate;
static int32_t s_dc_estimate;

esp_err_t aec_init(uint32_t sample_rate_hz)
{
    s_rate = sample_rate_hz;
    s_level = 1U;
    s_dc_estimate = 0;
    return ESP_OK;
}

esp_err_t aec_process(const int16_t *mic_buffer, const int16_t *speaker_reference, int16_t *output, size_t samples)
{
    (void)s_rate;
    ESP_RETURN_ON_FALSE(mic_buffer != NULL, ESP_ERR_INVALID_ARG, "aec_processor", "mic buffer is null");
    ESP_RETURN_ON_FALSE(output != NULL, ESP_ERR_INVALID_ARG, "aec_processor", "output is null");

    for (size_t i = 0; i < samples; ++i) {
        int32_t sample = mic_buffer[i];
        int32_t reference = (speaker_reference != NULL) ? (speaker_reference[i] / (int32_t)(4U + s_level)) : 0;

        /* Simple DC removal + noise gate + light echo suppression. */
        s_dc_estimate = ((s_dc_estimate * 63) + sample) / 64;
        sample -= s_dc_estimate;
        sample -= reference;

        if ((sample < (int32_t)(2U + s_level)) && (sample > -(int32_t)(2U + s_level))) {
            sample = 0;
        }

        if (sample > INT16_MAX) {
            sample = INT16_MAX;
        } else if (sample < INT16_MIN) {
            sample = INT16_MIN;
        }
        output[i] = (int16_t)sample;
    }
    return ESP_OK;
}

esp_err_t aec_set_aggressiveness(uint8_t level)
{
    s_level = (level > 10U) ? 10U : level;
    return ESP_OK;
}
