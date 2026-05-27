$UseVerifyBuild = $false
if ($args -contains "-UseVerifyBuild") {
    $UseVerifyBuild = $true
}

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
$buildDir = "build"

if ($UseVerifyBuild -and (Test-Path ".\build_verify\iov_esp32s3_ai_assistant.bin")) {
    $buildDir = "build_verify"
}

Write-Host "===== ESP32-S3 固件烧录工具 =====" -ForegroundColor Cyan
Write-Host "使用构建目录: $buildDir" -ForegroundColor Cyan
if ((Test-Path ".\build_verify\iov_esp32s3_ai_assistant.bin") -and -not $UseVerifyBuild) {
    Write-Host "提示：检测到 build_verify，但默认烧录当前 build；如需验证固件请传入 -UseVerifyBuild" -ForegroundColor Yellow
}
# 检测 COM 口
Write-Host "`n正在检测可用的 COM 口..." -ForegroundColor Green
$serialPorts = @(Get-CimInstance Win32_SerialPort | Select-Object DeviceID, Name)
$comPorts = @($serialPorts | Select-Object -ExpandProperty DeviceID)
if ($comPorts.Count -eq 0) {
    Write-Host "❌ 未检测到 COM 口！" -ForegroundColor Red
    Write-Host "解决步骤：" -ForegroundColor Yellow
    Write-Host "  1. 检查 USB 线是否正确连接"
    Write-Host "  2. 尝试使用不同的 USB 接口"
    Write-Host "  3. 检查 CH340/CH341 USB 驱动是否已安装"
    Write-Host "  4. 在'设备管理器'中查看设备是否有感叹号"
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

Write-Host "`n准备烧录..." -ForegroundColor Green
Write-Host "⚠️  重要提示：" -ForegroundColor Yellow
Write-Host "  · 确保设备已连接到电脑"
Write-Host "  · 如果烧录卡住，请按住'BOOT'按钮后短按'RST'按钮"
Write-Host "  · 然后立即重新运行此脚本"
Write-Host "`n开始烧录固件到 $selectedPort ..." -ForegroundColor Green

Write-Host ""
Write-Host "========== 开始烧录 ==========" -ForegroundColor Cyan
Write-Host ""

$startTime = Get-Date
try {
    & $pythonExe $idfPy -B $buildDir -p $selectedPort flash
    if ($LASTEXITCODE -ne 0) {
        throw "idf.py flash failed with exit code $LASTEXITCODE"
    }
    $duration = (Get-Date) - $startTime
    Write-Host ""
    Write-Host "========== 烧录完成 ==========" -ForegroundColor Green
    Write-Host "✓ 耗时: $($duration.TotalSeconds)秒" -ForegroundColor Green
    Write-Host ""
    Write-Host "下一步：查看串口监控输出" -ForegroundColor Cyan
    Write-Host "运行命令：" -ForegroundColor White
    Write-Host "  .\monitor.ps1" -ForegroundColor Cyan
    Write-Host ""
} catch {
    Write-Host ""
    Write-Host "❌ 烧录失败！" -ForegroundColor Red
    Write-Host "错误信息: $_" -ForegroundColor Red
    Write-Host "`n故障排除：" -ForegroundColor Yellow
    Write-Host "  1. 拔掉USB线，等2秒后重新插入"
    Write-Host "  2. 手动进入编程模式："
    Write-Host "     - 按住 BOOT 按钮"
    Write-Host "     - 短按 RST 按钮（不要松开BOOT）"
    Write-Host "     - 松开 BOOT 按钮"
    Write-Host "     - 立即重新运行脚本"
    Write-Host "  3. 检查USB驱动是否正确安装"
    exit 1
}
