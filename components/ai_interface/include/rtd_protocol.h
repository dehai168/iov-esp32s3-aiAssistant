#pragma once

#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    RTD_MESSAGE_FULL_CLIENT = 0x1,
    RTD_MESSAGE_AUDIO_ONLY_REQUEST = 0x2,
    RTD_MESSAGE_FULL_SERVER = 0x9,
    RTD_MESSAGE_AUDIO_ONLY_RESPONSE = 0xB,
    RTD_MESSAGE_ERROR = 0xF,
} rtd_message_type_t;

typedef struct {
    rtd_message_type_t type;
    uint8_t flags;
    uint8_t serialization;
    uint8_t compression;
    uint32_t error_code;
    int32_t sequence;
    uint32_t event_id;
    const uint8_t *session_id;
    size_t session_id_size;
    const uint8_t *payload;
    size_t payload_size;
} rtd_message_t;

esp_err_t rtd_pack_message(const rtd_message_t *message, uint8_t *buffer, size_t buffer_size, size_t *written);
esp_err_t rtd_unpack_message(const uint8_t *buffer, size_t buffer_size, rtd_message_t *message);

#ifdef __cplusplus
}
#endif
