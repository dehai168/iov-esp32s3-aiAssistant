#include "douyin_protocol_utils.h"

#include <string.h>

bool douyin_extract_json_string_field(const char *json, const char *key, char *output, size_t output_size)
{
    const char *key_pos;
    const char *value_pos;
    size_t written = 0U;

    if ((json == NULL) || (key == NULL) || (output == NULL) || (output_size == 0U)) {
        return false;
    }

    key_pos = strstr(json, key);
    if (key_pos == NULL) {
        return false;
    }

    value_pos = strchr(key_pos + strlen(key), ':');
    if (value_pos == NULL) {
        return false;
    }
    value_pos = strchr(value_pos, '"');
    if (value_pos == NULL) {
        return false;
    }
    ++value_pos;

    while ((*value_pos != '\0') && (*value_pos != '"') && ((written + 1U) < output_size)) {
        if ((*value_pos == '\\') && (value_pos[1] != '\0')) {
            ++value_pos;
        }
        output[written++] = *value_pos++;
    }

    output[written] = '\0';
    return written > 0U;
}

bool douyin_event_is_error(uint32_t event_id)
{
    return (event_id == 51U) || (event_id == 153U) || (event_id == 599U);
}

bool douyin_event_is_terminal(uint32_t event_id)
{
    return (event_id == 152U) || douyin_event_is_error(event_id);
}
