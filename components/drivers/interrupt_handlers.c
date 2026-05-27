#include "interrupt_handlers.h"

#include "button_input.h"
#include "esp_check.h"
#include "esp_log.h"

static const char *TAG = "interrupts";

esp_err_t interrupt_handlers_init(void)
{
    ESP_RETURN_ON_ERROR(button_input_init(), TAG, "button input init failed");
    ESP_LOGI(TAG, "GPIO button handlers initialized");
    return ESP_OK;
}

esp_err_t interrupt_handlers_poll(void)
{
    return button_input_poll();
}
