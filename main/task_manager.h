#pragma once

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t task_manager_init(void);
esp_err_t task_manager_tick(void);

#ifdef __cplusplus
}
#endif
