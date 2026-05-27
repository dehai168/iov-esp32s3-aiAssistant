#pragma once

#include <stddef.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

#define CONVERSATION_HISTORY_USER_TEXT_MAX 128U
#define CONVERSATION_HISTORY_AI_TEXT_MAX 256U
#define CONVERSATION_HISTORY_CAPACITY 8U

typedef enum {
    CONVERSATION_IDLE = 0,
    CONVERSATION_LISTENING,
    CONVERSATION_PROCESSING,
    CONVERSATION_SPEAKING,
    CONVERSATION_ERROR,
} conversation_state_t;

typedef struct {
    char user_text[CONVERSATION_HISTORY_USER_TEXT_MAX + 1U];
    char ai_text[CONVERSATION_HISTORY_AI_TEXT_MAX + 1U];
} conversation_history_entry_t;

esp_err_t conversation_manager_init(void);
esp_err_t session_start(void);
esp_err_t session_end(void);
conversation_state_t session_get_state(void);
esp_err_t session_add_history(const char *user_text, const char *ai_response);
size_t session_get_history_count(void);
const conversation_history_entry_t *session_get_history_entry(size_t index);

#ifdef __cplusplus
}
#endif
