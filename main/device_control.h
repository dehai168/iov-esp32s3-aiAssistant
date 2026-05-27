#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "button_input.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t device_control_init(void);
void device_control_handle_button(app_button_id_t button);
esp_err_t device_control_tick(void);
bool device_control_is_sleeping(void);
bool device_control_is_dialog_ready(void);
bool device_control_should_send_uplink(void);

#ifdef __cplusplus
}
#endif
