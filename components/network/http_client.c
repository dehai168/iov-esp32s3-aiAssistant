#include "http_client.h"

#include <stdio.h>

#include "esp_check.h"

static esp_err_t copy_placeholder_response(char *response, size_t response_size, const char *url)
{
    ESP_RETURN_ON_FALSE(response != NULL, ESP_ERR_INVALID_ARG, "http_client", "response is null");
    int written = snprintf(response, response_size, "{\"status\":\"stub\",\"url\":\"%s\"}", url);
    ESP_RETURN_ON_FALSE((written > 0) && ((size_t)written < response_size), ESP_ERR_INVALID_SIZE, "http_client", "response buffer too small");
    return ESP_OK;
}

esp_err_t http_client_get(const char *url, char *response, size_t response_size)
{
    ESP_RETURN_ON_FALSE(url != NULL, ESP_ERR_INVALID_ARG, "http_client", "url is null");
    return copy_placeholder_response(response, response_size, url);
}

esp_err_t http_client_post(const char *url, const char *payload, char *response, size_t response_size)
{
    (void)payload;
    ESP_RETURN_ON_FALSE(url != NULL, ESP_ERR_INVALID_ARG, "http_client", "url is null");
    return copy_placeholder_response(response, response_size, url);
}
