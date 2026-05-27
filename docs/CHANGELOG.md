# Changelog

## 0.1.0

- Initialized ESP-IDF project structure
- Added default configuration and validation layer
- Added event bus, logger and resource manager
- Added driver, network, UI, audio and AI component scaffolds
- Added main state machine, task manager and developer documentation
- Upgraded LCD path to real `esp_lcd` SPI IO and added first visible UI page rendering on screen
- Added a minimal built-in bitmap font and readable text rendering for core UI pages
- Added the first SoftAP provisioning portal flow for phone-based WiFi setup
- Added portal-side WiFi scan endpoint, captive-style redirects, and basic URL-decoded credential form handling
- Added portal-side WiFi status polling and a dedicated WiFi failure state on the device UI
- Added shared audio I2C bus support, ES7210 codec bring-up scaffolding, and TDM-based microphone RX path for the dual-mic capture chain
- Added real WebSocket-based Doubao connection headers, unified AI cloud config, and binary build validation for the production firmware
- Improved audio pipeline cadence, lightweight AEC processing, conversation history/state handling, and main-page animation behavior
- Added a standalone ESP-IDF unit-test app covering config, event bus, RTD protocol, and conversation manager modules
- Extracted WiFi portal status helpers and Doubao protocol utility helpers, with matching unit tests for business-logic regressions
- Added Doubao session-state transition helpers and unit tests to harden disconnect, terminal, and repeated-error handling
- Relaxed Doubao startup flow to continue with StartSession when ConnectionStarted is delayed, and added detailed TX/RX frame logs for board-side protocol debugging
- Throttled microphone uplink to a strict 20 ms cadence with a short post-session warmup, and skipped partial PCM frames to reduce early-session websocket disconnects
