#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

bool douyin_extract_json_string_field(const char *json, const char *key, char *output, size_t output_size);
bool douyin_event_is_error(uint32_t event_id);
bool douyin_event_is_terminal(uint32_t event_id);

#ifdef __cplusplus
}
#endif
