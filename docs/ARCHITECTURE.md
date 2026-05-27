# ESP32-S3 AI Assistant Architecture

## Layers

- `main/`: bootstrap, state machine, cooperative task tick
- `config/`: default settings and validation
- `components/drivers/`: LCD, LED, codec, I2S, SD card, interrupts
  Current status: LCD now uses ESP-IDF SPI LCD IO primitives, I2S uses ESP-IDF standard mode APIs, and ES8311 control uses ESP-IDF I2C master probe
- `components/network/`: WiFi, NVS persistence, API config, HTTP, WebSocket, OTA
- `components/ui/`: page routing and display-oriented modules
  Current status: QR page, WiFi status page, WiFi select page, password page and main page now render simple full-screen framebuffer scenes with built-in bitmap text and flush them to the LCD
- `components/audio/`: capture, AEC, codec, playback, pipeline
- `components/ai_interface/`: provider abstraction and Doubao adapter

## Boot Flow

1. Logger and event bus initialization
2. NVS and interrupt placeholder setup
3. Driver bootstrap for LCD, LED, codec, I2S, SD card
4. Resource, WiFi, UI, audio and conversation initialization
5. If no saved WiFi is found, the device enters SoftAP provisioning mode and serves a local config portal
6. After credentials are submitted, the device saves them, switches to STA mode, and connects to the target AP

## Runtime Model

- Modules exchange state through `event_bus`
- `main/task_manager.c` drives a lightweight cooperative loop
- UI page changes are state-machine driven
- Audio and AI interfaces are intentionally abstracted for future hardware-backed implementations
- Provisioning now follows a phone-based portal flow instead of on-device SSID selection
  Current status: SoftAP provisioning serves a local web page with WiFi scan results, returns a connecting page, and exposes a status API so the portal can show connecting, connected, and failed states
