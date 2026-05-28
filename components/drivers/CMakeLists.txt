idf_component_register(
    SRCS
        "board_config.c"
        "board_power.c"
        "audio_i2c_bus.c"
        "driver_common.c"
        "lcd_driver.c"
        "rgb_led.c"
        "es8311_driver.c"
        "es7210_driver.c"
        "i2s_audio.c"
        "sdcard_driver.c"
        "interrupt_handlers.c"
        "button_input.c"
    INCLUDE_DIRS "include"
    REQUIRES esp_timer driver esp_lcd esp_lcd_gc9107 esp_driver_i2c esp_driver_i2s esp_driver_rmt fatfs sdmmc esp_codec_dev config system led_strip
)
