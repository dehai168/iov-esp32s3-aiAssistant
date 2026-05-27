#pragma once

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t interrupt_handlers_init(void);
esp_err_t interrupt_handlers_poll(void);

#ifdef __cplusplus
}
#endif
