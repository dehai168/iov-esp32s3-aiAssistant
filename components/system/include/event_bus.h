#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"
#include "event_types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define APP_EVENT_BUS_QUEUE_LENGTH 16U

typedef void (*app_event_handler_t)(const app_event_t *event, void *user_ctx);

esp_err_t event_bus_init(void);
esp_err_t event_bus_publish(const app_event_t *event, uint32_t timeout_ms);
esp_err_t event_bus_subscribe(app_event_id_t event_id, app_event_handler_t handler, void *user_ctx);
esp_err_t event_bus_dispatch_once(uint32_t timeout_ms);
esp_err_t event_bus_deinit(void);
bool event_bus_is_ready(void);

#ifdef __cplusplus
}
#endif
