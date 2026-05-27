#include "interrupt_handlers.h"

#include "esp_log.h"

static const char *TAG = "interrupts";

esp_err_t interrupt_handlers_init(void)
{
    ESP_LOGI(TAG, "Interrupt handler placeholders initialized");
    return ESP_OK;
}
