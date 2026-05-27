#include "wifi_state_utils.h"

#include <ctype.h>

const char *wifi_portal_status_text(const wifi_state_t *state)
{
    if (state == NULL) {
        return "idle";
    }

    switch (state->status) {
    case WIFI_STATUS_CONNECTED:
        return "connected";
    case WIFI_STATUS_CONNECTING:
    case WIFI_STATUS_SCANNING:
        return "connecting";
    case WIFI_STATUS_DISCONNECTED:
        if (state->credentials_available) {
            return "failed";
        }
        return "idle";
    case WIFI_STATUS_PROVISIONING:
    case WIFI_STATUS_INITIALIZED:
    case WIFI_STATUS_UNINITIALIZED:
    default:
        return "idle";
    }
}

void wifi_json_escape_string(const char *src, char *dst, size_t dst_size)
{
    size_t src_idx = 0U;
    size_t dst_idx = 0U;

    if ((dst == NULL) || (dst_size == 0U)) {
        return;
    }

    if (src == NULL) {
        dst[0] = '\0';
        return;
    }

    while ((src[src_idx] != '\0') && (dst_idx + 1U < dst_size)) {
        if ((src[src_idx] == '\\') || (src[src_idx] == '"')) {
            if (dst_idx + 2U >= dst_size) {
                break;
            }
            dst[dst_idx++] = '\\';
        }
        dst[dst_idx++] = src[src_idx++];
    }

    dst[dst_idx] = '\0';
}
