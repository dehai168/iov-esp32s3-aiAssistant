#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t douyin_init(const char *api_key);
esp_err_t douyin_start_session(void);
esp_err_t douyin_send_audio(const uint8_t *buffer, size_t size);
esp_err_t douyin_end_audio(void);
esp_err_t douyin_receive_response(void);
void douyin_process_pending(void);
esp_err_t douyin_end_session(void);
bool douyin_is_tts_active(void);
bool douyin_is_session_active(void);

#ifdef __cplusplus
}
#endif
