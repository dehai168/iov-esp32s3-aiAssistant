#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

#define RES_BASE_PATH "/sdcard"
#define RES_GIF_DIR RES_BASE_PATH "/gif"
#define RES_QR_DIR RES_BASE_PATH "/qr"
#define RES_FONT_DIR RES_BASE_PATH "/fonts"
#define RES_AUDIO_DIR RES_BASE_PATH "/audio"

typedef enum {
    RES_TYPE_UNKNOWN = 0,
    RES_TYPE_GIF,
    RES_TYPE_QR_IMAGE,
    RES_TYPE_FONT,
    RES_TYPE_AUDIO,
} resource_type_t;

typedef struct {
    const char *logical_name;
    const char *relative_path;
    resource_type_t type;
    bool required;
} resource_descriptor_t;

esp_err_t res_manager_init(void);
bool res_manager_is_ready(void);
bool res_manager_is_supported_type(resource_type_t type);
esp_err_t res_manager_build_path(const resource_descriptor_t *descriptor, char *buffer, size_t buffer_size);
esp_err_t res_manager_read_resource(const resource_descriptor_t *descriptor, void *buffer, size_t buffer_size, size_t *bytes_read);

#ifdef __cplusplus
}
#endif
