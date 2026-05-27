#include "douyin_session_utils.h"

#include "douyin_protocol_utils.h"

enum {
    DOUYIN_EVENT_CONNECTION_STARTED = 50,
    DOUYIN_EVENT_CONNECTION_FAILED = 51,
    DOUYIN_EVENT_SESSION_STARTED = 150,
    DOUYIN_EVENT_SESSION_FINISHED = 152,
    DOUYIN_EVENT_SESSION_FAILED = 153,
};

uint32_t douyin_apply_session_event(uint32_t event_id, bool *connection_started, bool *session_started)
{
    uint32_t actions = DOUYIN_SESSION_ACTION_NONE;

    if ((connection_started == NULL) || (session_started == NULL)) {
        return actions;
    }

    switch (event_id) {
    case DOUYIN_EVENT_CONNECTION_STARTED:
        if (!(*connection_started)) {
            *connection_started = true;
            actions |= DOUYIN_SESSION_ACTION_CONNECTION_STARTED;
        }
        break;
    case DOUYIN_EVENT_SESSION_STARTED:
        if (!(*connection_started)) {
            *connection_started = true;
            actions |= DOUYIN_SESSION_ACTION_CONNECTION_STARTED;
        }
        if (!(*session_started)) {
            *session_started = true;
            actions |= DOUYIN_SESSION_ACTION_SESSION_STARTED;
        }
        break;
    case DOUYIN_EVENT_SESSION_FINISHED:
        if (*session_started) {
            *session_started = false;
            actions |= DOUYIN_SESSION_ACTION_SESSION_STOPPED;
        }
        break;
    case DOUYIN_EVENT_CONNECTION_FAILED:
    case DOUYIN_EVENT_SESSION_FAILED:
        if (*session_started) {
            *session_started = false;
            actions |= DOUYIN_SESSION_ACTION_SESSION_STOPPED;
        }
        if (*connection_started) {
            *connection_started = false;
            actions |= DOUYIN_SESSION_ACTION_CONNECTION_STOPPED;
        }
        actions |= DOUYIN_SESSION_ACTION_ERROR;
        break;
    default:
        if (douyin_event_is_error(event_id)) {
            if (*session_started) {
                *session_started = false;
                actions |= DOUYIN_SESSION_ACTION_SESSION_STOPPED;
            }
            if (*connection_started) {
                *connection_started = false;
                actions |= DOUYIN_SESSION_ACTION_CONNECTION_STOPPED;
            }
            actions |= DOUYIN_SESSION_ACTION_ERROR;
        } else if (douyin_event_is_terminal(event_id) && *session_started) {
            *session_started = false;
            actions |= DOUYIN_SESSION_ACTION_SESSION_STOPPED;
        }
        break;
    }

    return actions;
}
