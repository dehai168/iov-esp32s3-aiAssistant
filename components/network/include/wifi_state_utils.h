#pragma once

#include <stddef.h>

#include "wifi_manager.h"

#ifdef __cplusplus
extern "C" {
#endif

const char *wifi_portal_status_text(const wifi_state_t *state);
void wifi_json_escape_string(const char *src, char *dst, size_t dst_size);

#ifdef __cplusplus
}
#endif
