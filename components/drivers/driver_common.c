#include "driver_common.h"

#include "board_config.h"
#include "esp_check.h"

bool board_pins_ready(const int *pins, size_t pin_count)
{
    if (pins == NULL) {
        return false;
    }

    for (size_t i = 0; i < pin_count; ++i) {
        if (pins[i] == BOARD_PIN_UNUSED) {
            return false;
        }
    }

    return true;
}

esp_err_t board_require_pins(const char *tag, const int *pins, size_t pin_count)
{
    ESP_RETURN_ON_FALSE(board_pins_ready(pins, pin_count), ESP_ERR_NOT_SUPPORTED, tag, "board pins are not configured");
    return ESP_OK;
}
