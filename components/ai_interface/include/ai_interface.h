#pragma once

#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct ai_client ai_client_t;

typedef struct {
    esp_err_t (*init)(ai_client_t *client);
    esp_err_t (*start_session)(ai_client_t *client);
    esp_err_t (*send_audio)(ai_client_t *client, const uint8_t *buffer, size_t len);
    esp_err_t (*end_audio)(ai_client_t *client);
    esp_err_t (*poll)(ai_client_t *client);
    esp_err_t (*end_session)(ai_client_t *client);
} ai_client_ops_t;

struct ai_client {
    const char *name;
    const ai_client_ops_t *ops;
    void *ctx;
};

#ifdef __cplusplus
}
#endif
