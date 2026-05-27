#include "douyin_protocol_utils.h"
#include "unity.h"

TEST_CASE("douyin json string extractor reads content field", "[douyin]")
{
    char output[64];

    TEST_ASSERT_TRUE(douyin_extract_json_string_field("{\"content\":\"hello world\"}", "\"content\"", output, sizeof(output)));
    TEST_ASSERT_EQUAL_STRING("hello world", output);
}

TEST_CASE("douyin json string extractor handles escaped quotes", "[douyin]")
{
    char output[64];

    TEST_ASSERT_TRUE(douyin_extract_json_string_field("{\"content\":\"hello \\\"esp32\\\"\"}", "\"content\"", output, sizeof(output)));
    TEST_ASSERT_EQUAL_STRING("hello \"esp32\"", output);
}

TEST_CASE("douyin event helper identifies error events", "[douyin]")
{
    TEST_ASSERT_TRUE(douyin_event_is_error(51U));
    TEST_ASSERT_TRUE(douyin_event_is_error(153U));
    TEST_ASSERT_TRUE(douyin_event_is_error(599U));
    TEST_ASSERT_FALSE(douyin_event_is_error(150U));
}

TEST_CASE("douyin event helper identifies terminal events", "[douyin]")
{
    TEST_ASSERT_TRUE(douyin_event_is_terminal(152U));
    TEST_ASSERT_TRUE(douyin_event_is_terminal(359U));
    TEST_ASSERT_TRUE(douyin_event_is_terminal(599U));
    TEST_ASSERT_FALSE(douyin_event_is_terminal(550U));
}
