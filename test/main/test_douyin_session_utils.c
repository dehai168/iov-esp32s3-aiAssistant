#include "douyin_session_utils.h"
#include "unity.h"

TEST_CASE("douyin session helper starts connection and session once", "[douyin]")
{
    bool connection_started = false;
    bool session_started = false;
    uint32_t actions;

    actions = douyin_apply_session_event(50U, &connection_started, &session_started);
    TEST_ASSERT_BITS_HIGH(DOUYIN_SESSION_ACTION_CONNECTION_STARTED, actions);
    TEST_ASSERT_TRUE(connection_started);
    TEST_ASSERT_FALSE(session_started);

    actions = douyin_apply_session_event(150U, &connection_started, &session_started);
    TEST_ASSERT_BITS_HIGH(DOUYIN_SESSION_ACTION_SESSION_STARTED, actions);
    TEST_ASSERT_TRUE(connection_started);
    TEST_ASSERT_TRUE(session_started);

    actions = douyin_apply_session_event(150U, &connection_started, &session_started);
    TEST_ASSERT_EQUAL_UINT32(DOUYIN_SESSION_ACTION_NONE, actions);
}

TEST_CASE("douyin session helper handles terminal and error events idempotently", "[douyin]")
{
    bool connection_started = true;
    bool session_started = true;
    uint32_t actions;

    actions = douyin_apply_session_event(152U, &connection_started, &session_started);
    TEST_ASSERT_BITS_HIGH(DOUYIN_SESSION_ACTION_SESSION_STOPPED, actions);
    TEST_ASSERT_TRUE(connection_started);
    TEST_ASSERT_FALSE(session_started);

    actions = douyin_apply_session_event(152U, &connection_started, &session_started);
    TEST_ASSERT_EQUAL_UINT32(DOUYIN_SESSION_ACTION_NONE, actions);

    session_started = true;
    actions = douyin_apply_session_event(153U, &connection_started, &session_started);
    TEST_ASSERT_BITS_HIGH(DOUYIN_SESSION_ACTION_SESSION_STOPPED | DOUYIN_SESSION_ACTION_CONNECTION_STOPPED | DOUYIN_SESSION_ACTION_ERROR,
                          actions);
    TEST_ASSERT_FALSE(connection_started);
    TEST_ASSERT_FALSE(session_started);

    actions = douyin_apply_session_event(599U, &connection_started, &session_started);
    TEST_ASSERT_EQUAL_UINT32(DOUYIN_SESSION_ACTION_ERROR, actions);
}
