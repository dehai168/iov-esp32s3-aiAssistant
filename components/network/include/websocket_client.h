#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*ws_message_callback_t)(const uint8_t *data, size_t len, void *user_ctx);

typedef struct {
    const char *app_id;
    const char *access_key;
    const char *resource_id;
    const char *app_key;
    const char *connect_id;
} ws_auth_config_t;

typedef struct {
    bool connected;
    char url[192];
    uint32_t heartbeat_ms;
} websocket_client_state_t;

esp_err_t ws_connect(const char *url, const ws_auth_config_t *auth);
esp_err_t ws_disconnect(void);
esp_err_t ws_send_message(const void *message, size_t len);
esp_err_t ws_set_message_callback(ws_message_callback_t callback, void *user_ctx);
const websocket_client_state_t *ws_get_state(void);

#ifdef __cplusplus
}
#endif
