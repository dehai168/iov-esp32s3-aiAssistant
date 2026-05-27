$ErrorActionPreference = "Stop"

$IDF_PATH = "C:\Espressif\frameworks\esp-idf-v5.5"
$IDF_PYTHON_ENV_PATH = "C:\Espressif\python_env\idf5.5_py3.11_env"
$env:PATH = "C:\Espressif\tools\cmake\3.30.2\bin;C:\Espressif\tools\ninja\1.12.1;C:\Espressif\tools\xtensa-esp-elf\esp-14.2.0_20260121\xtensa-esp-elf\bin;$env:PATH"

# 设置必需的环境变量
$env:ESP_ROM_ELF_DIR = "$IDF_PATH\components\esp_rom\esp32s3\ld"
$env:IDF_PATH = $IDF_PATH
$env:IDF_PYTHON_ENV_PATH = $IDF_PYTHON_ENV_PATH

$pythonExe = "$IDF_PYTHON_ENV_PATH\Scripts\python.exe"
$idfPy = "$IDF_PATH\tools\idf.py"

Write-Host "===== ESP32-S3 串口监控工具 =====" -ForegroundColor Cyan
Write-Host ""

# 检测 COM 口
Write-Host "正在检测可用的 COM 口..." -ForegroundColor Green
$serialPorts = @(Get-CimInstance Win32_SerialPort | Select-Object DeviceID, Name)
$comPorts = @($serialPorts | Select-Object -ExpandProperty DeviceID)
if ($comPorts.Count -eq 0) {
    Write-Host "❌ 未检测到 COM 口！" -ForegroundColor Red
    exit 1
} elseif ($env:ESPPORT -and ($comPorts -contains $env:ESPPORT)) {
    $selectedPort = $env:ESPPORT
    Write-Host "✓ 使用 ESPPORT 指定的串口: $selectedPort" -ForegroundColor Green
} elseif ($comPorts.Count -eq 1) {
    $selectedPort = $comPorts[0]
    Write-Host "✓ 检测到 COM 口: $selectedPort" -ForegroundColor Green
} else {
    Write-Host "检测到多个 COM 口:" -ForegroundColor Cyan
    $serialPorts | ForEach-Object { Write-Host ("  {0}  {1}" -f $_.DeviceID, $_.Name) }
    $preferredPorts = @($serialPorts | Where-Object { $_.Name -match "USB|CP210|CH340|Silicon Labs|UART" } | Select-Object -ExpandProperty DeviceID)
    if ($preferredPorts.Count -gt 0) {
        $selectedPort = $preferredPorts[0]
        Write-Host "自动选择 USB 串口: $selectedPort" -ForegroundColor Yellow
    } else {
        $selectedPort = $comPorts[0]
        Write-Host "未识别到 USB 串口特征，使用第一个 COM 口: $selectedPort" -ForegroundColor Yellow
    }
}

Write-Host ""
Write-Host "连接到 $selectedPort (115200 baud)..." -ForegroundColor Green
Write-Host "提示：按 Ctrl+] 退出监控" -ForegroundColor Yellow
Write-Host ""
Write-Host "========== 开始监控串口 ==========" -ForegroundColor Cyan
Write-Host ""

# 连接到串口监控
& $pythonExe $idfPy -p $selectedPort monitor
if ($LASTEXITCODE -ne 0) {
    throw "idf.py monitor failed with exit code $LASTEXITCODE"
}

Write-Host ""
Write-Host "========== 监控已停止 ==========" -ForegroundColor Cyan
