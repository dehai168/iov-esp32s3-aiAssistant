#include <stdbool.h>

#include "event_bus.h"
#include "event_types.h"
#include "unity.h"

static bool s_handler_called;
static app_event_id_t s_last_event_id;
static uint32_t s_last_payload_size;

static void test_event_handler(const app_event_t *event, void *user_ctx)
{
    (void)user_ctx;
    s_handler_called = true;
    s_last_event_id = event->id;
    s_last_payload_size = event->payload_size;
}

TEST_CASE("event bus dispatches subscribed events", "[event_bus]")
{
    uint32_t payload = 0x12345678U;
    app_event_t event = {
        .id = APP_EVENT_AI_TEXT_RECEIVED,
        .payload = &payload,
        .payload_size = sizeof(payload),
    };

    s_handler_called = false;
    s_last_event_id = APP_EVENT_NONE;
    s_last_payload_size = 0U;

    TEST_ASSERT_EQUAL(ESP_OK, event_bus_init());
    TEST_ASSERT_EQUAL(ESP_OK, event_bus_subscribe(APP_EVENT_AI_TEXT_RECEIVED, test_event_handler, NULL));
    TEST_ASSERT_EQUAL(ESP_OK, event_bus_publish(&event, 0U));
    TEST_ASSERT_EQUAL(ESP_OK, event_bus_dispatch_once(0U));

    TEST_ASSERT_TRUE(s_handler_called);
    TEST_ASSERT_EQUAL(APP_EVENT_AI_TEXT_RECEIVED, s_last_event_id);
    TEST_ASSERT_EQUAL(sizeof(payload), s_last_payload_size);
    TEST_ASSERT_EQUAL(ESP_OK, event_bus_deinit());
}

TEST_CASE("event bus timestamps queued events", "[event_bus]")
{
    app_event_t event = {
        .id = APP_EVENT_AI_SESSION_STARTED,
        .timestamp_ms = 0U,
        .payload = NULL,
        .payload_size = 0U,
    };

    s_handler_called = false;
    s_last_event_id = APP_EVENT_NONE;

    TEST_ASSERT_EQUAL(ESP_OK, event_bus_init());
    TEST_ASSERT_EQUAL(ESP_OK, event_bus_subscribe(APP_EVENT_AI_SESSION_STARTED, test_event_handler, NULL));
    TEST_ASSERT_EQUAL(ESP_OK, event_bus_publish(&event, 0U));
    TEST_ASSERT_EQUAL(ESP_OK, event_bus_dispatch_once(0U));

    TEST_ASSERT_TRUE(s_handler_called);
    TEST_ASSERT_EQUAL(APP_EVENT_AI_SESSION_STARTED, s_last_event_id);
    TEST_ASSERT_EQUAL(ESP_OK, event_bus_deinit());
}
