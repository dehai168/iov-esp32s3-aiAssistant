# Testing

## Scope

The project now includes a standalone ESP-IDF unit-test app under [test/CMakeLists.txt](/C:/Users/dehai/Documents/CodeProject/iov-esp32s3-aiAssistant/test/CMakeLists.txt).

Current coverage focuses on modules that can be tested without board peripherals:

- config validation and AI runtime config overrides
- RTD protocol frame pack/unpack
- event bus publish/dispatch behavior
- conversation state transitions and bounded history
- WiFi portal status mapping and JSON escaping helpers
- Doubao event helper parsing, session-state transitions, and terminal/error event classification

## Build The Test App

From the project `test/` directory:

```powershell
$env:PATH='C:\Espressif\tools\cmake\3.30.2\bin;C:\Espressif\tools\ninja\1.12.1;C:\Espressif\tools\idf-exe\1.0.3;C:\Espressif\tools\xtensa-esp-elf\esp-14.2.0_20260121\xtensa-esp-elf\bin;' + $env:PATH
$env:IDF_PYTHON_ENV_PATH='C:\Espressif\python_env\idf5.5_py3.11_env'
$env:ESP_IDF_VERSION='5.5.3'
$env:ESP_ROM_ELF_DIR='C:\Espressif\tools\esp-rom-elf\20240305'
& 'C:\Espressif\python_env\idf5.5_py3.11_env\Scripts\python.exe' 'C:\Espressif\frameworks\esp-idf-v5.5\tools\idf.py' build
```

Generated test firmware:

- [test/build/iov_esp32s3_ai_assistant_tests.bin](/C:/Users/dehai/Documents/CodeProject/iov-esp32s3-aiAssistant/test/build/iov_esp32s3_ai_assistant_tests.bin)

## Current Limits

- Hardware-facing drivers are not unit-tested here.
- Audio quality, WiFi provisioning on device, LCD output, and codec bring-up still require board-level validation.
- The test app is intentionally source-level and avoids linking the full production driver graph.
