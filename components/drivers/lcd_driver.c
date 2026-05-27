#include "lcd_driver.h"

#include "board_config.h"
#include "driver/gpio.h"
#include "driver_common.h"
#include "driver/spi_master.h"
#include "esp_check.h"
#include "esp_lcd_io_spi.h"
#include "esp_lcd_panel_io.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define LCD_SPI_HOST SPI2_HOST
#define LCD_PIXEL_CLOCK_HZ (40 * 1000 * 1000)
#define LCD_CMD_BITS 8
#define LCD_PARAM_BITS 8
#define LCD_COL_OFFSET 2
#define LCD_ROW_OFFSET 1

typedef struct {
    uint8_t cmd;
    const uint8_t data[16];
    uint8_t data_bytes;
    uint16_t delay_ms;
} lcd_init_cmd_t;

static const lcd_init_cmd_t s_gc9107_init_cmds[] = {
    {0xFE, {0}, 0, 0},
    {0xEF, {0}, 0, 0},
    {0x3A, {0x05}, 1, 0},
    {0x36, {0x00}, 1, 0},
    {0x21, {0}, 0, 0},
    {0x11, {0}, 0, 120},
    {0x29, {0}, 0, 20},
};

static const char *TAG = "lcd_driver";
static bool s_spi_ready;
static esp_lcd_panel_io_handle_t s_lcd_io;
static lcd_state_t s_lcd_state = {
    .width = LCD_WIDTH,
    .height = LCD_HEIGHT,
    .brightness = 80U,
    .initialized = false,
};

static esp_err_t lcd_send_init_sequence(void)
{
    for (size_t i = 0; i < sizeof(s_gc9107_init_cmds) / sizeof(s_gc9107_init_cmds[0]); ++i) {
        const lcd_init_cmd_t *cmd = &s_gc9107_init_cmds[i];
        ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_param(s_lcd_io, cmd->cmd, cmd->data_bytes > 0 ? cmd->data : NULL, cmd->data_bytes), TAG, "lcd init sequence failed");
        if (cmd->delay_ms > 0U) {
            vTaskDelay(pdMS_TO_TICKS(cmd->delay_ms));
        }
    }
    return ESP_OK;
}

static esp_err_t lcd_set_window(uint16_t x_start, uint16_t y_start, uint16_t x_end, uint16_t y_end)
{
    uint8_t col_data[4] = {
        (uint8_t)(((x_start + LCD_COL_OFFSET) >> 8) & 0xFF),
        (uint8_t)((x_start + LCD_COL_OFFSET) & 0xFF),
        (uint8_t)(((x_end + LCD_COL_OFFSET) >> 8) & 0xFF),
        (uint8_t)((x_end + LCD_COL_OFFSET) & 0xFF),
    };
    uint8_t row_data[4] = {
        (uint8_t)(((y_start + LCD_ROW_OFFSET) >> 8) & 0xFF),
        (uint8_t)((y_start + LCD_ROW_OFFSET) & 0xFF),
        (uint8_t)(((y_end + LCD_ROW_OFFSET) >> 8) & 0xFF),
        (uint8_t)((y_end + LCD_ROW_OFFSET) & 0xFF),
    };

    ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_param(s_lcd_io, 0x2A, col_data, sizeof(col_data)), TAG, "set column window failed");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_param(s_lcd_io, 0x2B, row_data, sizeof(row_data)), TAG, "set row window failed");
    return ESP_OK;
}

esp_err_t lcd_init(void)
{
    const board_config_t *board = board_config_get();
    const int required_pins[] = {
        board->lcd.spi_mosi,
        board->lcd.spi_sclk,
        board->lcd.lcd_cs,
        board->lcd.lcd_dc,
        board->lcd.lcd_rst,
    };

    ESP_RETURN_ON_ERROR(board_require_pins(TAG, required_pins, sizeof(required_pins) / sizeof(required_pins[0])), TAG, "lcd pins not ready");

    if (!s_spi_ready) {
        spi_bus_config_t bus_cfg = {
            .mosi_io_num = board->lcd.spi_mosi,
            .miso_io_num = BOARD_PIN_UNUSED,
            .sclk_io_num = board->lcd.spi_sclk,
            .quadwp_io_num = BOARD_PIN_UNUSED,
            .quadhd_io_num = BOARD_PIN_UNUSED,
            .max_transfer_sz = LCD_WIDTH * LCD_HEIGHT * sizeof(uint16_t),
        };
        ESP_RETURN_ON_ERROR(spi_bus_initialize(LCD_SPI_HOST, &bus_cfg, SPI_DMA_CH_AUTO), TAG, "lcd spi bus init failed");
        s_spi_ready = true;
    }

    if (board->lcd.lcd_bl != BOARD_PIN_UNUSED) {
        gpio_config_t backlight_cfg = {
            .pin_bit_mask = 1ULL << board->lcd.lcd_bl,
            .mode = GPIO_MODE_OUTPUT,
            .pull_up_en = GPIO_PULLUP_DISABLE,
            .pull_down_en = GPIO_PULLDOWN_DISABLE,
            .intr_type = GPIO_INTR_DISABLE,
        };
        ESP_RETURN_ON_ERROR(gpio_config(&backlight_cfg), TAG, "lcd backlight gpio config failed");
    }

    gpio_config_t reset_cfg = {
        .pin_bit_mask = 1ULL << board->lcd.lcd_rst,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ESP_RETURN_ON_ERROR(gpio_config(&reset_cfg), TAG, "lcd reset gpio config failed");
    ESP_RETURN_ON_ERROR(gpio_set_level(board->lcd.lcd_rst, 0), TAG, "lcd reset low failed");
    vTaskDelay(pdMS_TO_TICKS(20));
    ESP_RETURN_ON_ERROR(gpio_set_level(board->lcd.lcd_rst, 1), TAG, "lcd reset high failed");
    vTaskDelay(pdMS_TO_TICKS(120));

    if (s_lcd_io == NULL) {
        esp_lcd_panel_io_spi_config_t io_cfg = {
            .cs_gpio_num = board->lcd.lcd_cs,
            .dc_gpio_num = board->lcd.lcd_dc,
            .spi_mode = 0,
            .pclk_hz = LCD_PIXEL_CLOCK_HZ,
            .trans_queue_depth = 4,
            .lcd_cmd_bits = LCD_CMD_BITS,
            .lcd_param_bits = LCD_PARAM_BITS,
        };
        ESP_RETURN_ON_ERROR(esp_lcd_new_panel_io_spi(LCD_SPI_HOST, &io_cfg, &s_lcd_io), TAG, "lcd panel io init failed");
    }

    ESP_RETURN_ON_ERROR(lcd_send_init_sequence(), TAG, "lcd init sequence failed");

    if (board->lcd.lcd_bl != BOARD_PIN_UNUSED) {
        ESP_RETURN_ON_ERROR(gpio_set_level(board->lcd.lcd_bl, 1), TAG, "lcd backlight enable failed");
    }

    s_lcd_state.initialized = true;
    (void)lcd_fill_color(0x0000U);

    ESP_LOGI(TAG,
             "LCD initialized: %ux%u, mosi=%d sclk=%d cs=%d dc=%d rst=%d bl=%d verified=%d",
             s_lcd_state.width,
             s_lcd_state.height,
             board->lcd.spi_mosi,
             board->lcd.spi_sclk,
             board->lcd.lcd_cs,
             board->lcd.lcd_dc,
             board->lcd.lcd_rst,
             board->lcd.lcd_bl,
             board->pins_verified);
    return ESP_OK;
}

esp_err_t lcd_fill_color(uint16_t rgb565)
{
    static uint16_t line_buffer[LCD_WIDTH];

    ESP_RETURN_ON_FALSE(s_lcd_state.initialized, ESP_ERR_INVALID_STATE, TAG, "lcd not initialized");

    for (size_t x = 0; x < LCD_WIDTH; ++x) {
        line_buffer[x] = rgb565;
    }

    ESP_RETURN_ON_ERROR(lcd_set_window(0, 0, LCD_WIDTH - 1U, LCD_HEIGHT - 1U), TAG, "lcd set window failed");
    for (uint16_t y = 0; y < LCD_HEIGHT; ++y) {
        ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_color(s_lcd_io, 0x2C, line_buffer, sizeof(line_buffer)), TAG, "lcd fill failed");
        (void)y;
    }
    return ESP_OK;
}

esp_err_t lcd_write_frame(const uint16_t *buffer, size_t pixel_count)
{
    ESP_RETURN_ON_FALSE(s_lcd_state.initialized, ESP_ERR_INVALID_STATE, TAG, "lcd not initialized");
    ESP_RETURN_ON_FALSE(buffer != NULL, ESP_ERR_INVALID_ARG, TAG, "buffer is null");
    ESP_RETURN_ON_FALSE(pixel_count == ((size_t)LCD_WIDTH * (size_t)LCD_HEIGHT), ESP_ERR_INVALID_SIZE, TAG, "frame size must match full screen");
    ESP_RETURN_ON_ERROR(lcd_set_window(0, 0, LCD_WIDTH - 1U, LCD_HEIGHT - 1U), TAG, "lcd set window failed");
    return esp_lcd_panel_io_tx_color(s_lcd_io, 0x2C, buffer, pixel_count * sizeof(uint16_t));
}

esp_err_t lcd_set_brightness(uint8_t level)
{
    const board_config_t *board = board_config_get();
    ESP_RETURN_ON_FALSE(level <= 100U, ESP_ERR_INVALID_ARG, TAG, "brightness out of range");
    ESP_RETURN_ON_FALSE(s_lcd_state.initialized, ESP_ERR_INVALID_STATE, TAG, "lcd not initialized");
    s_lcd_state.brightness = level;
    if (board->lcd.lcd_bl != BOARD_PIN_UNUSED) {
        ESP_RETURN_ON_ERROR(gpio_set_level(board->lcd.lcd_bl, level > 0U ? 1 : 0), TAG, "set backlight failed");
    }
    return ESP_OK;
}

const lcd_state_t *lcd_get_state(void)
{
    return &s_lcd_state;
}
