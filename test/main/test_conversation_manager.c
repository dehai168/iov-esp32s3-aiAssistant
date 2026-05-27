#include <stdio.h>
#include <string.h>

#include "conversation_manager.h"
#include "event_bus.h"
#include "event_types.h"
#include "unity.h"

static void test_publish_simple_event(app_event_id_t id, void *payload, uint32_t payload_size)
{
    app_event_t event = {
        .id = id,
        .payload = payload,
        .payload_size = payload_size,
    };

    TEST_ASSERT_EQUAL(ESP_OK, event_bus_publish(&event, 0U));
    TEST_ASSERT_EQUAL(ESP_OK, event_bus_dispatch_once(0U));
}

TEST_CASE("conversation manager tracks state transitions from events", "[conversation]")
{
    uint8_t level = 0U;

    TEST_ASSERT_EQUAL(ESP_OK, event_bus_init());
    TEST_ASSERT_EQUAL(ESP_OK, conversation_manager_init());
    TEST_ASSERT_EQUAL(CONVERSATION_IDLE, session_get_state());

    test_publish_simple_event(APP_EVENT_AI_SESSION_STARTED, NULL, 0U);
    TEST_ASSERT_EQUAL(CONVERSATION_LISTENING, session_get_state());

    level = 0U;
    test_publish_simple_event(APP_EVENT_AUDIO_LEVEL_UPDATED, &level, sizeof(level));
    TEST_ASSERT_EQUAL(CONVERSATION_PROCESSING, session_get_state());

    level = 42U;
    test_publish_simple_event(APP_EVENT_AUDIO_LEVEL_UPDATED, &level, sizeof(level));
    TEST_ASSERT_EQUAL(CONVERSATION_LISTENING, session_get_state());

    TEST_ASSERT_EQUAL(ESP_OK, event_bus_deinit());
}

TEST_CASE("conversation manager stores bounded history", "[conversation]")
{
    TEST_ASSERT_EQUAL(ESP_OK, event_bus_init());
    TEST_ASSERT_EQUAL(ESP_OK, conversation_manager_init());

    for (int i = 0; i < 10; ++i) {
        char user_text[32];
        char ai_text[32];
        snprintf(user_text, sizeof(user_text), "user-%d", i);
        snprintf(ai_text, sizeof(ai_text), "ai-%d", i);
        TEST_ASSERT_EQUAL(ESP_OK, session_add_history(user_text, ai_text));
    }

    TEST_ASSERT_EQUAL(CONVERSATION_HISTORY_CAPACITY, session_get_history_count());
    const conversation_history_entry_t *first = session_get_history_entry(0U);
    const conversation_history_entry_t *last = session_get_history_entry(session_get_history_count() - 1U);
    TEST_ASSERT_NOT_NULL(first);
    TEST_ASSERT_NOT_NULL(last);
    TEST_ASSERT_EQUAL_STRING("user-2", first->user_text);
    TEST_ASSERT_EQUAL_STRING("ai-9", last->ai_text);

    TEST_ASSERT_EQUAL(ESP_OK, event_bus_deinit());
}
