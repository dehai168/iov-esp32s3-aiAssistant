#include "lcd_driver.h"

#include "board_config.h"
#include "driver/gpio.h"
#include "driver_common.h"
#include "driver/spi_master.h"
#include "esp_check.h"
#include "esp_lcd_gc9107.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define LCD_SPI_HOST SPI2_HOST
#define LCD_PIXEL_CLOCK_HZ (40 * 1000 * 1000)

/* Waveshare ESP32-S3-LCD-0.85 (xiaozhi-esp32 board config). */
#define LCD_SPI_MODE 3
#define LCD_COL_OFFSET 2
#define LCD_ROW_OFFSET 1

static const char *TAG = "lcd_driver";
static bool s_spi_ready;
static esp_lcd_panel_io_handle_t s_lcd_io;
static esp_lcd_panel_handle_t s_panel;
static lcd_state_t s_lcd_state = {
    .width = LCD_WIDTH,
    .height = LCD_HEIGHT,
    .brightness = 80U,
    .initialized = false,
};

/* ESP-IDF 5.5 SPI panel IO has no swap_color_bytes; swap in software for GC9107. */
static uint16_t lcd_color_to_panel(uint16_t color)
{
    return (uint16_t)((color << 8) | (color >> 8));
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
        ESP_RETURN_ON_ERROR(gpio_set_level(board->lcd.lcd_bl, 1), TAG, "lcd backlight on failed");
    }

    if (s_lcd_io == NULL) {
        esp_lcd_panel_io_spi_config_t io_cfg = {
            .cs_gpio_num = board->lcd.lcd_cs,
            .dc_gpio_num = board->lcd.lcd_dc,
            .spi_mode = LCD_SPI_MODE,
            .pclk_hz = LCD_PIXEL_CLOCK_HZ,
            .trans_queue_depth = 10,
            .lcd_cmd_bits = 8,
            .lcd_param_bits = 8,
        };
        ESP_RETURN_ON_ERROR(esp_lcd_new_panel_io_spi(LCD_SPI_HOST, &io_cfg, &s_lcd_io), TAG, "lcd panel io init failed");
    }

    if (s_panel == NULL) {
        esp_lcd_panel_dev_config_t panel_cfg = {
            .reset_gpio_num = board->lcd.lcd_rst,
            .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_BGR,
            .bits_per_pixel = 16,
        };
        ESP_RETURN_ON_ERROR(esp_lcd_new_panel_gc9107(s_lcd_io, &panel_cfg, &s_panel), TAG, "gc9107 panel create failed");
    }

    ESP_RETURN_ON_ERROR(esp_lcd_panel_reset(s_panel), TAG, "lcd panel reset failed");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_init(s_panel), TAG, "lcd panel init failed");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_mirror(s_panel, true, true), TAG, "lcd mirror failed");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_swap_xy(s_panel, false), TAG, "lcd swap xy failed");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_invert_color(s_panel, true), TAG, "lcd invert failed");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_set_gap(s_panel, LCD_COL_OFFSET, LCD_ROW_OFFSET), TAG, "lcd gap failed");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_disp_on_off(s_panel, true), TAG, "lcd display on failed");

    s_lcd_state.initialized = true;
    (void)lcd_fill_color(0x0000U);

    ESP_LOGI(TAG, "GC9107 LCD ready (spi_mode=%d, BGR, gap=%d,%d)", LCD_SPI_MODE, LCD_COL_OFFSET, LCD_ROW_OFFSET);
    return ESP_OK;
}

esp_err_t lcd_fill_color(uint16_t rgb565)
{
    static uint16_t line_buffer[LCD_WIDTH];

    ESP_RETURN_ON_FALSE(s_lcd_state.initialized, ESP_ERR_INVALID_STATE, TAG, "lcd not initialized");

    for (size_t x = 0; x < LCD_WIDTH; ++x) {
        line_buffer[x] = lcd_color_to_panel(rgb565);
    }

    for (uint16_t y = 0; y < LCD_HEIGHT; ++y) {
        ESP_RETURN_ON_ERROR(esp_lcd_panel_draw_bitmap(s_panel, 0, y, LCD_WIDTH, (uint16_t)(y + 1U), line_buffer),
                            TAG,
                            "lcd fill line failed");
    }
    return ESP_OK;
}

esp_err_t lcd_write_frame(const uint16_t *buffer, size_t pixel_count)
{
    static uint16_t line_buffer[LCD_WIDTH];

    ESP_RETURN_ON_FALSE(s_lcd_state.initialized, ESP_ERR_INVALID_STATE, TAG, "lcd not initialized");
    ESP_RETURN_ON_FALSE(buffer != NULL, ESP_ERR_INVALID_ARG, TAG, "buffer is null");
    ESP_RETURN_ON_FALSE(pixel_count == ((size_t)LCD_WIDTH * (size_t)LCD_HEIGHT), ESP_ERR_INVALID_SIZE, TAG, "frame size must match full screen");

    for (uint16_t y = 0; y < LCD_HEIGHT; ++y) {
        const uint16_t *row = &buffer[(size_t)y * LCD_WIDTH];
        for (size_t x = 0; x < LCD_WIDTH; ++x) {
            line_buffer[x] = lcd_color_to_panel(row[x]);
        }
        ESP_RETURN_ON_ERROR(esp_lcd_panel_draw_bitmap(s_panel, 0, y, LCD_WIDTH, (uint16_t)(y + 1U), line_buffer),
                            TAG,
                            "lcd frame line failed");
    }
    return ESP_OK;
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
