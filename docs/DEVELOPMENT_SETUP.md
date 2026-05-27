# Development Setup

## Windows

1. Install Espressif tools and ESP-IDF v5.5.x
2. Confirm the local framework path is `C:\Espressif\frameworks\esp-idf-v5.5`
3. Use the ESP-IDF Python environment under `C:\Espressif\python_env\idf5.5_py3.11_env`
4. Open an ESP-IDF PowerShell prompt or use the provided batch scripts
5. Set the target with `idf.py set-target esp32s3`
6. Build with `build.bat`

## Suggested Workflow

- Keep hardware-specific pin definitions centralized before driver bring-up
- Replace current stub implementations one module at a time
- Use the event bus to avoid direct coupling across major features
