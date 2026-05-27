#pragma once

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t ota_check_update(void);
esp_err_t ota_download_and_install(const char *url);
esp_err_t ota_rollback(void);

#ifdef __cplusplus
}
#endif
