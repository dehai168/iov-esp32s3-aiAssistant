# Board Bring-up Notes

## Current Status

- Board-level pin mapping has been isolated into `board_config`.
- The following pins have been extracted from Waveshare's ESP32-S3-LCD-0.85 examples:
- LCD: `MOSI=39`, `SCLK=38`, `CS=21`, `DC=45`, `RST=40`, `BL=46`
- Audio output / codec control: `I2C_SDA=42`, `I2C_SCL=41`, `PA_CTRL=7`, `MCLK=8`, `BCLK=9`, `LRCK=10`, `DOUT=12`
- Audio input data: `DIN=11` is currently wired into the project as a board inference that matches the free I2S routing pattern around the documented audio pins; this still requires on-device validation
- SD_MMC: `CLK=16`, `CMD=15`, `D0=17`, `D1=18`, `D2=13`, `D3=14`
- WS2812: `DATA=48`, `COUNT=8`
- Buttons: `BTN1=0`, `BTN2=5`, `BTN3=4`
- Power hold: `BAT_EN=2`
- Based on Waveshare's official product page, the board lists both ES8311 and ES7210 alongside the dual-microphone module, so the capture path needs a dedicated ES7210-side bring-up instead of routing microphones only through ES8311.
- Drivers log the expected pin roles during initialization, and modules that still lack required pins return `ESP_ERR_NOT_SUPPORTED`.

## Files

- `components/drivers/include/board_config.h`
- `components/drivers/board_config.c`

## Next Step

Use the known pins below to upgrade each module onto native ESP-IDF APIs:

- LCD init to `esp_lcd` SPI panel setup
  Current status: SPI bus + panel IO + GC9107 init command sequence + full-frame flush are now wired in `lcd_driver.c`
- ES8311 init to real I2C register programming
- ES8311 control bus
  Current status: `es8311_driver.c` now performs reset, clock manager setup, I2S 16-bit data format setup, analog power/path enable, ADC PGA setup, DAC volume setup and mute control over I2C
- ES7210 init to real dual-mic ADC bring-up
  Current status: `es7210_driver.c` now uses Espressif's `esp_codec_dev` ES7210 codec path with shared audio I2C, two-mic selection, input gain setup, and I2S RX binding
- I2S audio init to ESP-IDF standard mode/channel configuration
  Current status: speaker TX uses ESP-IDF standard mode, while microphone RX now uses ESP-IDF TDM mode in `i2s_audio.c`; `audio_capture.c` reads real samples from I2S instead of fabricating silence
- SD card init to `esp_vfs_fat_sdspi` or `sdmmc_host`
  Current status: `sdcard_driver.c` now uses `esp_vfs_fat_sdmmc_mount()` with the Waveshare 4-bit SDMMC pin mapping
