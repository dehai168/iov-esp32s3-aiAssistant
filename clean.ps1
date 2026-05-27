$IDF_PATH = "C:\Espressif\frameworks\esp-idf-v5.5"
$IDF_PYTHON_ENV_PATH = "C:\Espressif\python_env\idf5.5_py3.11_env"
$env:PATH = "C:\Espressif\tools\cmake\3.30.2\bin;C:\Espressif\tools\ninja\1.12.1;C:\Espressif\tools\xtensa-esp-elf\esp-14.2.0_20260121\xtensa-esp-elf\bin;$env:PATH"

# 设置必需的环境变量
$env:ESP_ROM_ELF_DIR = "$IDF_PATH\components\esp_rom\esp32s3\ld"
$env:IDF_PATH = $IDF_PATH
$env:IDF_PYTHON_ENV_PATH = $IDF_PYTHON_ENV_PATH

$pythonExe = "$IDF_PYTHON_ENV_PATH\Scripts\python.exe"
$idfPy = "$IDF_PATH\tools\idf.py"

Write-Host "清理编译输出..." -ForegroundColor Green
& $pythonExe $idfPy set-target esp32s3
& $pythonExe $idfPy fullclean

Write-Host "清理完成！" -ForegroundColor Green
