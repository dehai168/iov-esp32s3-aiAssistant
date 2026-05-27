#include "board_power.h"

#include "board_config.h"
#include "driver/gpio.h"
#include "esp_check.h"
#include "esp_log.h"

static const char *TAG = "board_power";

esp_err_t board_power_init(void)
{
    const board_config_t *board = board_config_get();

    if (board->power.bat_enable == BOARD_PIN_UNUSED) {
        ESP_LOGW(TAG, "BAT_EN is not configured");
        return ESP_ERR_NOT_SUPPORTED;
    }

    gpio_config_t power_cfg = {
        .pin_bit_mask = 1ULL << board->power.bat_enable,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };

    ESP_RETURN_ON_ERROR(gpio_config(&power_cfg), TAG, "bat enable gpio config failed");
    ESP_RETURN_ON_ERROR(gpio_set_level(board->power.bat_enable, 1), TAG, "bat enable set high failed");
    ESP_LOGI(TAG, "BAT_EN asserted on GPIO%d", board->power.bat_enable);
    return ESP_OK;
}
