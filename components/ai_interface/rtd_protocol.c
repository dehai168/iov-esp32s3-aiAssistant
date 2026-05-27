#include "rtd_protocol.h"

#include <string.h>
#include <stdbool.h>

#include "esp_check.h"

static bool rtd_is_uuid_like_bytes(const uint8_t *data, size_t size)
{
    static const uint8_t dash_positions[] = {8U, 13U, 18U, 23U};

    if ((data == NULL) || (size != 36U)) {
        return false;
    }

    for (size_t index = 0; index < size; ++index) {
        bool is_dash_position = false;
        for (size_t dash_index = 0; dash_index < sizeof(dash_positions); ++dash_index) {
            if (index == dash_positions[dash_index]) {
                is_dash_position = true;
                break;
            }
        }

        if (is_dash_position) {
            if (data[index] != '-') {
                return false;
            }
            continue;
        }

        uint8_t current = data[index];
        if (!(((current >= '0') && (current <= '9')) ||
              ((current >= 'a') && (current <= 'f')) ||
              ((current >= 'A') && (current <= 'F')))) {
            return false;
        }
    }

    return true;
}

esp_err_t rtd_pack_message(const rtd_message_t *message, uint8_t *buffer, size_t buffer_size, size_t *written)
{
    const bool has_sequence = (message->flags & 0x03U) != 0U;
    const bool has_event = (message->flags & 0x04U) != 0U;
    const size_t optional_size = (has_sequence ? 4U : 0U) +
                                 (has_event ? 4U : 0U) +
                                 ((message->session_id != NULL) ? (4U + message->session_id_size) : 0U);
    const size_t header_size = 4U;
    const size_t payload_size_field = 4U;

    ESP_RETURN_ON_FALSE(message != NULL, ESP_ERR_INVALID_ARG, "rtd_protocol", "message is null");
    ESP_RETURN_ON_FALSE(buffer != NULL, ESP_ERR_INVALID_ARG, "rtd_protocol", "buffer is null");
    ESP_RETURN_ON_FALSE(buffer_size >= (header_size + optional_size + payload_size_field + message->payload_size),
                        ESP_ERR_INVALID_SIZE,
                        "rtd_protocol",
                        "buffer too small");

    buffer[0] = (uint8_t)((0x1U << 4) | 0x1U);
    buffer[1] = (uint8_t)(((uint8_t)message->type << 4) | (message->flags & 0x0FU));
    buffer[2] = (uint8_t)(((message->serialization & 0x0FU) << 4) | (message->compression & 0x0FU));
    buffer[3] = 0x00U;

    size_t offset = 4U;
    if (has_sequence) {
        uint32_t sequence = (uint32_t)message->sequence;
        buffer[offset + 0U] = (uint8_t)((sequence >> 24) & 0xFFU);
        buffer[offset + 1U] = (uint8_t)((sequence >> 16) & 0xFFU);
        buffer[offset + 2U] = (uint8_t)((sequence >> 8) & 0xFFU);
        buffer[offset + 3U] = (uint8_t)(sequence & 0xFFU);
        offset += 4U;
    }
    if (has_event) {
        buffer[offset + 0U] = (uint8_t)((message->event_id >> 24) & 0xFFU);
        buffer[offset + 1U] = (uint8_t)((message->event_id >> 16) & 0xFFU);
        buffer[offset + 2U] = (uint8_t)((message->event_id >> 8) & 0xFFU);
        buffer[offset + 3U] = (uint8_t)(message->event_id & 0xFFU);
        offset += 4U;
    }

    if (message->session_id != NULL) {
        buffer[offset + 0U] = (uint8_t)((message->session_id_size >> 24) & 0xFFU);
        buffer[offset + 1U] = (uint8_t)((message->session_id_size >> 16) & 0xFFU);
        buffer[offset + 2U] = (uint8_t)((message->session_id_size >> 8) & 0xFFU);
        buffer[offset + 3U] = (uint8_t)(message->session_id_size & 0xFFU);
        offset += 4U;
        if (message->session_id_size > 0U) {
            memcpy(&buffer[offset], message->session_id, message->session_id_size);
            offset += message->session_id_size;
        }
    }

    buffer[offset + 0U] = (uint8_t)((message->payload_size >> 24) & 0xFFU);
    buffer[offset + 1U] = (uint8_t)((message->payload_size >> 16) & 0xFFU);
    buffer[offset + 2U] = (uint8_t)((message->payload_size >> 8) & 0xFFU);
    buffer[offset + 3U] = (uint8_t)(message->payload_size & 0xFFU);
    offset += 4U;

    if ((message->payload != NULL) && (message->payload_size > 0U)) {
        memcpy(&buffer[offset], message->payload, message->payload_size);
    }
    if (written != NULL) {
        *written = header_size + optional_size + payload_size_field + message->payload_size;
    }
    return ESP_OK;
}

esp_err_t rtd_unpack_message(const uint8_t *buffer, size_t buffer_size, rtd_message_t *message)
{
    ESP_RETURN_ON_FALSE(buffer != NULL, ESP_ERR_INVALID_ARG, "rtd_protocol", "buffer is null");
    ESP_RETURN_ON_FALSE(message != NULL, ESP_ERR_INVALID_ARG, "rtd_protocol", "message is null");
    ESP_RETURN_ON_FALSE(buffer_size >= 12U, ESP_ERR_INVALID_SIZE, "rtd_protocol", "buffer too small");
    message->type = (rtd_message_type_t)((buffer[1] >> 4) & 0x0FU);
    message->flags = buffer[1] & 0x0FU;
    message->serialization = (buffer[2] >> 4) & 0x0FU;
    message->compression = buffer[2] & 0x0FU;
    message->error_code = 0U;
    message->sequence = 0;
    message->event_id = 0U;
    message->session_id = NULL;
    message->session_id_size = 0U;

    if (message->type == RTD_MESSAGE_ERROR) {
        ESP_RETURN_ON_FALSE(buffer_size >= 12U, ESP_ERR_INVALID_SIZE, "rtd_protocol", "error frame too small");
        message->error_code = ((uint32_t)buffer[4] << 24) |
                              ((uint32_t)buffer[5] << 16) |
                              ((uint32_t)buffer[6] << 8) |
                              (uint32_t)buffer[7];
        message->payload_size = ((uint32_t)buffer[8] << 24) |
                                ((uint32_t)buffer[9] << 16) |
                                ((uint32_t)buffer[10] << 8) |
                                (uint32_t)buffer[11];
        ESP_RETURN_ON_FALSE(buffer_size >= (12U + message->payload_size), ESP_ERR_INVALID_SIZE, "rtd_protocol", "error payload truncated");
        message->payload = &buffer[12];
        return ESP_OK;
    }

    size_t offset = 4U;
    if ((message->flags & 0x03U) != 0U) {
        ESP_RETURN_ON_FALSE(buffer_size >= (offset + 4U), ESP_ERR_INVALID_SIZE, "rtd_protocol", "sequence missing");
        message->sequence = (int32_t)(((uint32_t)buffer[offset + 0U] << 24) |
                                      ((uint32_t)buffer[offset + 1U] << 16) |
                                      ((uint32_t)buffer[offset + 2U] << 8) |
                                      (uint32_t)buffer[offset + 3U]);
        offset += 4U;
    }
    if ((message->flags & 0x04U) != 0U) {
        ESP_RETURN_ON_FALSE(buffer_size >= (offset + 4U), ESP_ERR_INVALID_SIZE, "rtd_protocol", "event id missing");
        message->event_id = ((uint32_t)buffer[offset + 0U] << 24) |
                            ((uint32_t)buffer[offset + 1U] << 16) |
                            ((uint32_t)buffer[offset + 2U] << 8) |
                            (uint32_t)buffer[offset + 3U];
        offset += 4U;
    }

    if (buffer_size >= (offset + 40U)) {
        uint32_t possible_session_id_size = ((uint32_t)buffer[offset + 0U] << 24) |
                                            ((uint32_t)buffer[offset + 1U] << 16) |
                                            ((uint32_t)buffer[offset + 2U] << 8) |
                                            (uint32_t)buffer[offset + 3U];
        if ((possible_session_id_size == 36U) &&
            (buffer_size >= (12U + possible_session_id_size)) &&
            rtd_is_uuid_like_bytes(&buffer[offset + 4U], possible_session_id_size)) {
            message->session_id_size = possible_session_id_size;
            message->session_id = &buffer[offset + 4U];
            offset += 4U + possible_session_id_size;
        }
    }

    ESP_RETURN_ON_FALSE(buffer_size >= (offset + 4U), ESP_ERR_INVALID_SIZE, "rtd_protocol", "payload size missing");
    message->payload_size = ((uint32_t)buffer[offset + 0U] << 24) |
                            ((uint32_t)buffer[offset + 1U] << 16) |
                            ((uint32_t)buffer[offset + 2U] << 8) |
                            (uint32_t)buffer[offset + 3U];
    offset += 4U;
    ESP_RETURN_ON_FALSE(buffer_size >= (offset + message->payload_size), ESP_ERR_INVALID_SIZE, "rtd_protocol", "payload truncated");
    message->payload = &buffer[offset];
    return ESP_OK;
}
