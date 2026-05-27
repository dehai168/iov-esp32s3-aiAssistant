#include "conversation_manager.h"

#include <stdbool.h>
#include <string.h>

#include "esp_check.h"
#include "event_bus.h"
#include "event_types.h"

static conversation_state_t s_state = CONVERSATION_IDLE;
static conversation_history_entry_t s_history[CONVERSATION_HISTORY_CAPACITY];
static size_t s_history_count;
static bool s_subscribed;

static void conversation_copy_text(char *dst, size_t dst_size, const char *src)
{
    if ((dst == NULL) || (dst_size == 0U)) {
        return;
    }
    if (src == NULL) {
        dst[0] = '\0';
        return;
    }
    strncpy(dst, src, dst_size - 1U);
    dst[dst_size - 1U] = '\0';
}

static void conversation_push_history(const char *user_text, const char *ai_response)
{
    size_t index;

    if (s_history_count < CONVERSATION_HISTORY_CAPACITY) {
        index = s_history_count++;
    } else {
        memmove(&s_history[0], &s_history[1], (CONVERSATION_HISTORY_CAPACITY - 1U) * sizeof(s_history[0]));
        index = CONVERSATION_HISTORY_CAPACITY - 1U;
    }

    memset(&s_history[index], 0, sizeof(s_history[index]));
    conversation_copy_text(s_history[index].user_text, sizeof(s_history[index].user_text), user_text);
    conversation_copy_text(s_history[index].ai_text, sizeof(s_history[index].ai_text), ai_response);
}

static void conversation_event_handler(const app_event_t *event, void *user_ctx)
{
    (void)user_ctx;
    if (event == NULL) {
        return;
    }

    switch (event->id) {
    case APP_EVENT_AI_SESSION_STARTED:
        s_state = CONVERSATION_LISTENING;
        break;
    case APP_EVENT_AUDIO_LEVEL_UPDATED:
        if ((event->payload != NULL) && (event->payload_size >= sizeof(uint8_t))) {
            uint8_t level = *((const uint8_t *)event->payload);
            if ((level > 10U) && (s_state != CONVERSATION_SPEAKING)) {
                s_state = CONVERSATION_LISTENING;
            } else if ((level <= 10U) && (s_state == CONVERSATION_LISTENING)) {
                s_state = CONVERSATION_PROCESSING;
            }
        }
        break;
    case APP_EVENT_AI_TEXT_RECEIVED:
        if ((event->payload != NULL) && (event->payload_size > 0U)) {
            conversation_push_history(NULL, (const char *)event->payload);
        }
        s_state = CONVERSATION_SPEAKING;
        break;
    case APP_EVENT_AI_SESSION_STOPPED:
        s_state = CONVERSATION_IDLE;
        break;
    case APP_EVENT_SYSTEM_ERROR:
        s_state = CONVERSATION_ERROR;
        break;
    default:
        break;
    }
}

esp_err_t conversation_manager_init(void)
{
    s_state = CONVERSATION_IDLE;
    s_history_count = 0U;
    memset(s_history, 0, sizeof(s_history));
    if (!s_subscribed) {
        ESP_RETURN_ON_ERROR(event_bus_subscribe(APP_EVENT_NONE, conversation_event_handler, NULL),
                            "conversation_manager",
                            "subscribe conversation events failed");
        s_subscribed = true;
    }
    return ESP_OK;
}

esp_err_t session_start(void)
{
    s_state = CONVERSATION_LISTENING;
    return ESP_OK;
}

esp_err_t session_end(void)
{
    s_state = CONVERSATION_IDLE;
    return ESP_OK;
}

conversation_state_t session_get_state(void)
{
    return s_state;
}

esp_err_t session_add_history(const char *user_text, const char *ai_response)
{
    conversation_push_history(user_text, ai_response);
    return ESP_OK;
}

size_t session_get_history_count(void)
{
    return s_history_count;
}

const conversation_history_entry_t *session_get_history_entry(size_t index)
{
    if (index >= s_history_count) {
        return NULL;
    }
    return &s_history[index];
}
