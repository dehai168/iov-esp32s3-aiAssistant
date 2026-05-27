#include <string.h>

#include "rtd_protocol.h"
#include "unity.h"

TEST_CASE("rtd pack and unpack preserves message fields", "[rtd]")
{
    static const uint8_t payload[] = {0x11, 0x22, 0x33, 0x44};
    uint8_t frame[32];
    size_t written = 0U;
    rtd_message_t input = {
        .type = RTD_MESSAGE_FULL_CLIENT,
        .flags = 0x04U,
        .serialization = 0x01U,
        .compression = 0x00U,
        .sequence = 0,
        .event_id = 100U,
        .session_id = NULL,
        .session_id_size = 0U,
        .payload = payload,
        .payload_size = sizeof(payload),
    };
    rtd_message_t output = {0};

    TEST_ASSERT_EQUAL(ESP_OK, rtd_pack_message(&input, frame, sizeof(frame), &written));
    TEST_ASSERT_EQUAL(12U + sizeof(payload), written);
    TEST_ASSERT_EQUAL(ESP_OK, rtd_unpack_message(frame, written, &output));
    TEST_ASSERT_EQUAL(input.type, output.type);
    TEST_ASSERT_EQUAL(input.flags, output.flags);
    TEST_ASSERT_EQUAL(input.serialization, output.serialization);
    TEST_ASSERT_EQUAL(input.compression, output.compression);
    TEST_ASSERT_EQUAL(input.event_id, output.event_id);
    TEST_ASSERT_EQUAL(0U, output.session_id_size);
    TEST_ASSERT_EQUAL(sizeof(payload), output.payload_size);
    TEST_ASSERT_EQUAL_MEMORY(payload, output.payload, sizeof(payload));
}

TEST_CASE("rtd pack and unpack supports session id", "[rtd]")
{
    static const uint8_t payload[] = {0x7B, 0x7D};
    static const uint8_t session_id[] = "75a6126e-427f-49a1-a2c1-621143cb9db3";
    uint8_t frame[128];
    size_t written = 0U;
    rtd_message_t input = {
        .type = RTD_MESSAGE_FULL_CLIENT,
        .flags = 0x04U,
        .serialization = 0x01U,
        .compression = 0x00U,
        .sequence = 0,
        .event_id = 100U,
        .session_id = session_id,
        .session_id_size = sizeof(session_id) - 1U,
        .payload = payload,
        .payload_size = sizeof(payload),
    };
    rtd_message_t output = {0};

    TEST_ASSERT_EQUAL(ESP_OK, rtd_pack_message(&input, frame, sizeof(frame), &written));
    TEST_ASSERT_EQUAL(16U + sizeof(session_id) - 1U + sizeof(payload), written);
    TEST_ASSERT_EQUAL(ESP_OK, rtd_unpack_message(frame, written, &output));
    TEST_ASSERT_EQUAL(input.event_id, output.event_id);
    TEST_ASSERT_EQUAL(sizeof(session_id) - 1U, output.session_id_size);
    TEST_ASSERT_EQUAL_MEMORY(session_id, output.session_id, sizeof(session_id) - 1U);
    TEST_ASSERT_EQUAL(sizeof(payload), output.payload_size);
    TEST_ASSERT_EQUAL_MEMORY(payload, output.payload, sizeof(payload));
}

TEST_CASE("rtd unpack rejects truncated payload", "[rtd]")
{
    uint8_t frame[16] = {
        0x11, 0x14, 0x10, 0x00,
        0x00, 0x00, 0x00, 0x64,
        0x00, 0x00, 0x00, 0x08,
        0x01, 0x02, 0x03, 0x04,
    };
    rtd_message_t output = {0};

    TEST_ASSERT_EQUAL(ESP_ERR_INVALID_SIZE, rtd_unpack_message(frame, sizeof(frame), &output));
}

TEST_CASE("rtd pack and unpack supports audio sequence field", "[rtd]")
{
    static const uint8_t payload[] = {0x01, 0x02, 0x03, 0x04};
    static const uint8_t session_id[] = "75a6126e-427f-49a1-a2c1-621143cb9db3";
    uint8_t frame[128];
    size_t written = 0U;
    rtd_message_t input = {
        .type = RTD_MESSAGE_AUDIO_ONLY_REQUEST,
        .flags = 0x04U,
        .serialization = 0x00U,
        .compression = 0x00U,
        .sequence = 0,
        .event_id = 200U,
        .session_id = session_id,
        .session_id_size = sizeof(session_id) - 1U,
        .payload = payload,
        .payload_size = sizeof(payload),
    };
    rtd_message_t output = {0};

    TEST_ASSERT_EQUAL(ESP_OK, rtd_pack_message(&input, frame, sizeof(frame), &written));
    TEST_ASSERT_EQUAL(20U + sizeof(session_id) - 1U + sizeof(payload), written);
    TEST_ASSERT_EQUAL(ESP_OK, rtd_unpack_message(frame, written, &output));
    TEST_ASSERT_EQUAL(input.flags, output.flags);
    TEST_ASSERT_EQUAL(0, output.sequence);
    TEST_ASSERT_EQUAL(input.event_id, output.event_id);
    TEST_ASSERT_EQUAL(sizeof(session_id) - 1U, output.session_id_size);
    TEST_ASSERT_EQUAL_MEMORY(session_id, output.session_id, sizeof(session_id) - 1U);
    TEST_ASSERT_EQUAL(sizeof(payload), output.payload_size);
    TEST_ASSERT_EQUAL_MEMORY(payload, output.payload, sizeof(payload));
}

TEST_CASE("rtd unpack does not misread payload size as session id", "[rtd]")
{
    static const uint8_t payload[] = "{\"code\":1,\"msg\":\"bad token\"}";
    uint8_t frame[128] = {0};
    rtd_message_t output = {0};
    size_t payload_size = sizeof(payload) - 1U;

    frame[0] = 0x11;
    frame[1] = 0x94;
    frame[2] = 0x10;
    frame[3] = 0x00;
    frame[4] = 0x00;
    frame[5] = 0x00;
    frame[6] = 0x01;
    frame[7] = 0x2C;
    frame[8] = 0x00;
    frame[9] = 0x00;
    frame[10] = 0x00;
    frame[11] = (uint8_t)payload_size;
    memcpy(&frame[12], payload, payload_size);

    TEST_ASSERT_EQUAL(ESP_OK, rtd_unpack_message(frame, 12U + payload_size, &output));
    TEST_ASSERT_EQUAL(0U, output.session_id_size);
    TEST_ASSERT_EQUAL(payload_size, output.payload_size);
    TEST_ASSERT_EQUAL_MEMORY(payload, output.payload, payload_size);
}

TEST_CASE("rtd unpack supports error information frame", "[rtd]")
{
    static const uint8_t payload[] = "{\"error\":\"bad audio\"}";
    uint8_t frame[64] = {0};
    rtd_message_t output = {0};
    size_t payload_size = sizeof(payload) - 1U;

    frame[0] = 0x11;
    frame[1] = 0xF0;
    frame[2] = 0x10;
    frame[3] = 0x00;
    frame[4] = 0x02;
    frame[5] = 0xAE;
    frame[6] = 0xA5;
    frame[7] = 0x40;
    frame[8] = 0x00;
    frame[9] = 0x00;
    frame[10] = 0x00;
    frame[11] = (uint8_t)payload_size;
    memcpy(&frame[12], payload, payload_size);

    TEST_ASSERT_EQUAL(ESP_OK, rtd_unpack_message(frame, 12U + payload_size, &output));
    TEST_ASSERT_EQUAL(RTD_MESSAGE_ERROR, output.type);
    TEST_ASSERT_EQUAL_UINT32(45000000U, output.error_code);
    TEST_ASSERT_EQUAL(0U, output.event_id);
    TEST_ASSERT_EQUAL(payload_size, output.payload_size);
    TEST_ASSERT_EQUAL_MEMORY(payload, output.payload, payload_size);
}
