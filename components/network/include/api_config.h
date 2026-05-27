#pragma once

#include "config.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

const ai_config_data_t *api_config_get(void);
esp_err_t api_config_set(const ai_config_data_t *config);

#ifdef __cplusplus
}
#endif
