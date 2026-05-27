# Troubleshooting

## Build fails

- Confirm `IDF_PATH` is set
- Confirm the ESP-IDF environment is activated

## No assets found

- Check the SD card mount path and resource directory layout

## WiFi flow does not reach connected state

- `wifi_manager.c` now uses ESP-IDF WiFi APIs, so failures are more likely caused by missing credentials, RF environment, or incomplete board bring-up
- Check whether valid SSID/password were saved in NVS
- Confirm the board has completed real antenna and power bring-up

## Driver bring-up stalls

- Current LCD, ES8311, I2S and SD card modules still need verified GPIO mappings
- Fill in `board_config.c` with the real pin definitions before expecting hardware peripherals to work
