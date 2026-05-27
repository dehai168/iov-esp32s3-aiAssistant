#include "res_manager.h"

#include <stdio.h>
#include <string.h>

#include "esp_check.h"
#include "esp_log.h"
#include "sdcard_driver.h"

static const char *TAG = "res_manager";
static bool s_ready;

bool res_manager_is_supported_type(resource_type_t type)
{
    switch (type) {
    case RES_TYPE_GIF:
    case RES_TYPE_QR_IMAGE:
    case RES_TYPE_FONT:
    case RES_TYPE_AUDIO:
        return true;
    case RES_TYPE_UNKNOWN:
    default:
        return false;
    }
}

esp_err_t res_manager_init(void)
{
    s_ready = true;
    ESP_LOGI(TAG, "resource manager initialized with base path: %s", RES_BASE_PATH);
    return ESP_OK;
}

bool res_manager_is_ready(void)
{
    return s_ready;
}

esp_err_t res_manager_build_path(const resource_descriptor_t *descriptor, char *buffer, size_t buffer_size)
{
    ESP_RETURN_ON_FALSE(s_ready, ESP_ERR_INVALID_STATE, TAG, "resource manager not initialized");
    ESP_RETURN_ON_FALSE(descriptor != NULL, ESP_ERR_INVALID_ARG, TAG, "descriptor is null");
    ESP_RETURN_ON_FALSE(buffer != NULL, ESP_ERR_INVALID_ARG, TAG, "buffer is null");
    ESP_RETURN_ON_FALSE(buffer_size > 0U, ESP_ERR_INVALID_ARG, TAG, "buffer size is zero");
    ESP_RETURN_ON_FALSE(descriptor->relative_path != NULL, ESP_ERR_INVALID_ARG, TAG, "relative_path is null");

    int written = snprintf(buffer, buffer_size, "%s/%s", RES_BASE_PATH, descriptor->relative_path);
    ESP_RETURN_ON_FALSE((written > 0) && ((size_t)written < buffer_size), ESP_ERR_INVALID_SIZE, TAG, "resource path truncated");

    return ESP_OK;
}

esp_err_t res_manager_read_resource(const resource_descriptor_t *descriptor, void *buffer, size_t buffer_size, size_t *bytes_read)
{
    char resource_path[256];

    ESP_RETURN_ON_FALSE(s_ready, ESP_ERR_INVALID_STATE, TAG, "resource manager not initialized");
    ESP_RETURN_ON_FALSE(descriptor != NULL, ESP_ERR_INVALID_ARG, TAG, "descriptor is null");
    ESP_RETURN_ON_FALSE(buffer != NULL, ESP_ERR_INVALID_ARG, TAG, "buffer is null");
    ESP_RETURN_ON_FALSE(buffer_size > 0U, ESP_ERR_INVALID_ARG, TAG, "buffer size is zero");
    ESP_RETURN_ON_FALSE(res_manager_is_supported_type(descriptor->type), ESP_ERR_NOT_SUPPORTED, TAG, "unsupported resource type");

    ESP_RETURN_ON_ERROR(res_manager_build_path(descriptor, resource_path, sizeof(resource_path)), TAG, "build resource path failed");
    return sdcard_read_file(resource_path, buffer, buffer_size, bytes_read);
}
