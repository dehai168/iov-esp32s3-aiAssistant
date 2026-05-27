#pragma once

#include <stddef.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t http_client_get(const char *url, char *response, size_t response_size);
esp_err_t http_client_post(const char *url, const char *payload, char *response, size_t response_size);

#ifdef __cplusplus
}
#endif
