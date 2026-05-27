#include "audio_codec.h"

#include <math.h>
#include <string.h>

#include "esp_check.h"

esp_err_t audio_encode_to_opus(const int16_t *pcm_buffer, size_t pcm_samples, uint8_t *opus_buffer, size_t opus_buffer_size, size_t *encoded_size)
{
    size_t bytes_to_copy;

    ESP_RETURN_ON_FALSE(pcm_buffer != NULL, ESP_ERR_INVALID_ARG, "audio_codec", "pcm buffer is null");
    ESP_RETURN_ON_FALSE(opus_buffer != NULL, ESP_ERR_INVALID_ARG, "audio_codec", "opus buffer is null");
    /* Fallback transport encoding: keep raw little-endian PCM for realtime upload. */
    bytes_to_copy = pcm_samples * sizeof(int16_t);
    if (bytes_to_copy > opus_buffer_size) {
        bytes_to_copy = opus_buffer_size;
    }
    memcpy(opus_buffer, pcm_buffer, bytes_to_copy);
    if (encoded_size != NULL) {
        *encoded_size = bytes_to_copy;
    }
    return ESP_OK;
}

esp_err_t audio_decode_from_opus(const uint8_t *opus_buffer, size_t opus_size, int16_t *pcm_buffer, size_t pcm_buffer_samples, size_t *decoded_samples)
{
    size_t samples_to_copy;

    ESP_RETURN_ON_FALSE(opus_buffer != NULL, ESP_ERR_INVALID_ARG, "audio_codec", "opus buffer is null");
    ESP_RETURN_ON_FALSE(pcm_buffer != NULL, ESP_ERR_INVALID_ARG, "audio_codec", "pcm buffer is null");
    samples_to_copy = opus_size / sizeof(int16_t);
    if (samples_to_copy > pcm_buffer_samples) {
        samples_to_copy = pcm_buffer_samples;
    }
    memcpy(pcm_buffer, opus_buffer, samples_to_copy * sizeof(int16_t));
    if (decoded_samples != NULL) {
        *decoded_samples = samples_to_copy;
    }
    return ESP_OK;
}

esp_err_t audio_resample(const int16_t *input, size_t input_samples, int16_t *output, size_t output_samples, uint32_t in_rate, uint32_t out_rate, size_t *written_samples)
{
    size_t count;

    ESP_RETURN_ON_FALSE(input != NULL, ESP_ERR_INVALID_ARG, "audio_codec", "input is null");
    ESP_RETURN_ON_FALSE(output != NULL, ESP_ERR_INVALID_ARG, "audio_codec", "output is null");
    ESP_RETURN_ON_FALSE(in_rate > 0U, ESP_ERR_INVALID_ARG, "audio_codec", "input rate is zero");
    ESP_RETURN_ON_FALSE(out_rate > 0U, ESP_ERR_INVALID_ARG, "audio_codec", "output rate is zero");

    if (in_rate == out_rate) {
        count = (input_samples < output_samples) ? input_samples : output_samples;
        memcpy(output, input, count * sizeof(int16_t));
    } else if ((in_rate % out_rate) == 0U) {
        uint32_t step = in_rate / out_rate;
        count = 0U;
        for (size_t out_index = 0; out_index < output_samples; ++out_index) {
            size_t source_index = out_index * step;
            int32_t sum = 0;

            if ((source_index + step) > input_samples) {
                break;
            }
            for (uint32_t tap = 0U; tap < step; ++tap) {
                sum += input[source_index + tap];
            }
            output[out_index] = (int16_t)(sum / (int32_t)step);
            count++;
        }
    } else {
        double ratio = (double)in_rate / (double)out_rate;
        count = output_samples;
        for (size_t i = 0; i < output_samples; ++i) {
            size_t source_index = (size_t)(i * ratio);
            if (source_index >= input_samples) {
                count = i;
                break;
            }
            output[i] = input[source_index];
        }
    }

    if (written_samples != NULL) {
        *written_samples = count;
    }
    return ESP_OK;
}
