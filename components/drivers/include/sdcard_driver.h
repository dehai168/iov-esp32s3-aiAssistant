#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    bool mounted;
    char mount_point[32];
} sdcard_state_t;

esp_err_t sdcard_init(void);
esp_err_t sdcard_read_file(const char *path, void *buffer, size_t buffer_size, size_t *bytes_read);
bool sdcard_file_exists(const char *path);
esp_err_t sdcard_list_files(const char *path);
const sdcard_state_t *sdcard_get_state(void);

#ifdef __cplusplus
}
#endif
