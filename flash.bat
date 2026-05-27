@echo off
setlocal

set "IDF_PATH=C:\Espressif\frameworks\esp-idf-v5.5"
set "IDF_PYTHON_ENV_PATH=C:\Espressif\python_env\idf5.5_py3.11_env"
set "PATH=C:\Espressif\tools\cmake\3.30.2\bin;C:\Espressif\tools\ninja\1.12.1;C:\Espressif\tools\xtensa-esp-elf\esp-14.2.0_20260121\xtensa-esp-elf\bin;%PATH%"
set "BUILD_DIR=build"

if exist "build_verify\iov_esp32s3_ai_assistant.bin" set "BUILD_DIR=build_verify"

REM 设置必需的环境变量以避免 CMake 错误
set "ESP_ROM_ELF_DIR=%IDF_PATH%\components\esp_rom\esp32s3\ld"

echo Using build directory: %BUILD_DIR%
"%IDF_PYTHON_ENV_PATH%\Scripts\python.exe" "%IDF_PATH%\tools\idf.py" -B %BUILD_DIR% set-target esp32s3
"%IDF_PYTHON_ENV_PATH%\Scripts\python.exe" "%IDF_PATH%\tools\idf.py" -B %BUILD_DIR% -p COM4 flash monitor
