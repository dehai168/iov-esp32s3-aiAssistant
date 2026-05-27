#include "ai_response_handler.h"

#include "conversation_manager.h"
#include "esp_check.h"

esp_err_t process_ai_response(const char *text)
{
    ESP_RETURN_ON_FALSE(text != NULL, ESP_ERR_INVALID_ARG, "ai_response_handler", "text is null");
    return session_add_history(NULL, text);
}

esp_err_t tts_synthesize(const char *text, uint8_t *audio_buffer, size_t audio_buffer_size, size_t *audio_size)
{
    ESP_RETURN_ON_FALSE(text != NULL, ESP_ERR_INVALID_ARG, "ai_response_handler", "text is null");
    ESP_RETURN_ON_FALSE(audio_buffer != NULL, ESP_ERR_INVALID_ARG, "ai_response_handler", "audio buffer is null");
    ESP_RETURN_ON_FALSE(audio_size != NULL, ESP_ERR_INVALID_ARG, "ai_response_handler", "audio size is null");
    (void)audio_buffer_size;
    audio_buffer[0] = 0U;
    *audio_size = 0U;
    return ESP_ERR_NOT_SUPPORTED;
}

esp_err_t tts_play_audio(const uint8_t *audio_data, size_t audio_size)
{
    ESP_RETURN_ON_FALSE(audio_data != NULL, ESP_ERR_INVALID_ARG, "ai_response_handler", "audio data is null");
    ESP_RETURN_ON_FALSE(audio_size > 0U, ESP_ERR_INVALID_SIZE, "ai_response_handler", "audio size is zero");
    return ESP_OK;
}
