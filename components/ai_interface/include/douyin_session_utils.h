#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    DOUYIN_SESSION_ACTION_NONE = 0,
    DOUYIN_SESSION_ACTION_CONNECTION_STARTED = 1 << 0,
    DOUYIN_SESSION_ACTION_SESSION_STARTED = 1 << 1,
    DOUYIN_SESSION_ACTION_SESSION_STOPPED = 1 << 2,
    DOUYIN_SESSION_ACTION_CONNECTION_STOPPED = 1 << 3,
    DOUYIN_SESSION_ACTION_ERROR = 1 << 4,
} douyin_session_action_t;

uint32_t douyin_apply_session_event(uint32_t event_id, bool *connection_started, bool *session_started);

#ifdef __cplusplus
}
#endif
