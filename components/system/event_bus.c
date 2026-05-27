#include "event_bus.h"

#include <string.h>

#include "esp_check.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"

#define APP_EVENT_SUBSCRIBER_COUNT 12U

typedef struct {
    bool in_use;
    app_event_id_t event_id;
    app_event_handler_t handler;
    void *user_ctx;
} event_subscription_t;

static const char *TAG = "event_bus";

static QueueHandle_t s_event_queue;
static SemaphoreHandle_t s_lock;
static event_subscription_t s_subscriptions[APP_EVENT_SUBSCRIBER_COUNT];

static uint32_t event_bus_timestamp_ms(void)
{
    return (uint32_t)(esp_timer_get_time() / 1000ULL);
}

bool event_bus_is_ready(void)
{
    return (s_event_queue != NULL) && (s_lock != NULL);
}

esp_err_t event_bus_init(void)
{
    if (event_bus_is_ready()) {
        return ESP_OK;
    }

    s_event_queue = xQueueCreate(APP_EVENT_BUS_QUEUE_LENGTH, sizeof(app_event_t));
    ESP_RETURN_ON_FALSE(s_event_queue != NULL, ESP_ERR_NO_MEM, TAG, "failed to create queue");

    s_lock = xSemaphoreCreateMutex();
    if (s_lock == NULL) {
        vQueueDelete(s_event_queue);
        s_event_queue = NULL;
        return ESP_ERR_NO_MEM;
    }

    memset(s_subscriptions, 0, sizeof(s_subscriptions));
    ESP_LOGI(TAG, "event bus initialized");
    return ESP_OK;
}

esp_err_t event_bus_publish(const app_event_t *event, uint32_t timeout_ms)
{
    app_event_t queued_event;

    ESP_RETURN_ON_FALSE(event_bus_is_ready(), ESP_ERR_INVALID_STATE, TAG, "event bus not initialized");
    ESP_RETURN_ON_FALSE(event != NULL, ESP_ERR_INVALID_ARG, TAG, "event is null");

    queued_event = *event;
    if (queued_event.timestamp_ms == 0U) {
        queued_event.timestamp_ms = event_bus_timestamp_ms();
    }

    BaseType_t ok = xQueueSend(
        s_event_queue,
        &queued_event,
        pdMS_TO_TICKS(timeout_ms));

    return (ok == pdTRUE) ? ESP_OK : ESP_ERR_TIMEOUT;
}

esp_err_t event_bus_subscribe(app_event_id_t event_id, app_event_handler_t handler, void *user_ctx)
{
    ESP_RETURN_ON_FALSE(event_bus_is_ready(), ESP_ERR_INVALID_STATE, TAG, "event bus not initialized");
    ESP_RETURN_ON_FALSE(handler != NULL, ESP_ERR_INVALID_ARG, TAG, "handler is null");

    ESP_RETURN_ON_FALSE(xSemaphoreTake(s_lock, pdMS_TO_TICKS(50U)) == pdTRUE, ESP_ERR_TIMEOUT, TAG, "lock timeout");

    esp_err_t ret = ESP_ERR_NO_MEM;
    for (size_t i = 0; i < APP_EVENT_SUBSCRIBER_COUNT; ++i) {
        if (!s_subscriptions[i].in_use) {
            s_subscriptions[i].in_use = true;
            s_subscriptions[i].event_id = event_id;
            s_subscriptions[i].handler = handler;
            s_subscriptions[i].user_ctx = user_ctx;
            ret = ESP_OK;
            break;
        }
    }

    xSemaphoreGive(s_lock);
    return ret;
}

esp_err_t event_bus_dispatch_once(uint32_t timeout_ms)
{
    app_event_t event;

    ESP_RETURN_ON_FALSE(event_bus_is_ready(), ESP_ERR_INVALID_STATE, TAG, "event bus not initialized");

    BaseType_t ok = xQueueReceive(s_event_queue, &event, pdMS_TO_TICKS(timeout_ms));
    if (ok != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }

    ESP_RETURN_ON_FALSE(xSemaphoreTake(s_lock, pdMS_TO_TICKS(50U)) == pdTRUE, ESP_ERR_TIMEOUT, TAG, "lock timeout");
    for (size_t i = 0; i < APP_EVENT_SUBSCRIBER_COUNT; ++i) {
        if (!s_subscriptions[i].in_use) {
            continue;
        }

        if ((s_subscriptions[i].event_id == event.id) || (s_subscriptions[i].event_id == APP_EVENT_NONE)) {
            s_subscriptions[i].handler(&event, s_subscriptions[i].user_ctx);
        }
    }
    xSemaphoreGive(s_lock);

    return ESP_OK;
}

esp_err_t event_bus_deinit(void)
{
    if (s_lock != NULL) {
        vSemaphoreDelete(s_lock);
        s_lock = NULL;
    }

    if (s_event_queue != NULL) {
        vQueueDelete(s_event_queue);
        s_event_queue = NULL;
    }

    memset(s_subscriptions, 0, sizeof(s_subscriptions));
    return ESP_OK;
}
