$IDF_PATH = "C:\Espressif\frameworks\esp-idf-v5.5"
$pythonExe = "C:\Espressif\python_env\idf5.5_py3.11_env\Scripts\python.exe"

Write-Host "===== ESP32-S3 USB 诊断工具 =====" -ForegroundColor Cyan
Write-Host ""

# 1. 检查 COM 口
Write-Host "【1】检查可用的 COM 口" -ForegroundColor Green
$comPorts = Get-WmiObject Win32_SerialPort | Select-Object Name, DeviceID, Description, Status
if ($comPorts) {
    $comPorts | Format-Table -AutoSize
} else {
    Write-Host "❌ 未检测到 COM 口！" -ForegroundColor Red
}
Write-Host ""

# 2. 检查 USB 设备
Write-Host "【2】检查 USB 设备" -ForegroundColor Green
$usbDevices = Get-WmiObject Win32_USBHub | Select-Object Name, Manufacturer, Status
if ($usbDevices) {
    $usbDevices | Format-Table -AutoSize -Wrap
} else {
    Write-Host "未检测到 USB 设备" -ForegroundColor Yellow
}
Write-Host ""

# 3. 检查 PnP 设备（包括未识别的设备）
Write-Host "【3】检查所有串口相关设备（包括未识别设备）" -ForegroundColor Green
$pnpDevices = Get-WmiObject Win32_PnPDevice | Where-Object { $_.Name -match "(COM|USB|Serial|CH340|CH341|FTDI)" }
if ($pnpDevices) {
    $pnpDevices | Select-Object Name, ConfigManagerErrorCode, Status | Format-Table -AutoSize
    Write-Host ""
    Write-Host "说明：" -ForegroundColor Cyan
    Write-Host "  ConfigManagerErrorCode = 0: 正常" -ForegroundColor Green
    Write-Host "  ConfigManagerErrorCode = 10: 驱动失败或需要重新安装" -ForegroundColor Red
    Write-Host "  ConfigManagerErrorCode = 43: 硬件被 Windows 删除" -ForegroundColor Red
} else {
    Write-Host "未检测到相关设备" -ForegroundColor Yellow
}
Write-Host ""

# 4. 尝试使用 esptool 检测设备
Write-Host "【4】使用 ESP-IDF 工具检测设备" -ForegroundColor Green
try {
    $output = & $pythonExe -m esptool chip_id 2>&1
    if ($LASTEXITCODE -eq 0) {
        Write-Host "✓ 设备检测成功！" -ForegroundColor Green
        Write-Host $output
    } else {
        Write-Host "❌ 检测失败（可能是烧录模式问题）" -ForegroundColor Red
        Write-Host "输出: $output" -ForegroundColor Yellow
        Write-Host ""
        Write-Host "解决步骤：" -ForegroundColor Cyan
        Write-Host "  1. 按住'BOOT'按钮" -ForegroundColor White
        Write-Host "  2. 短按'RST'按钮" -ForegroundColor White
        Write-Host "  3. 松开'BOOT'按钮" -ForegroundColor White
        Write-Host "  4. 重新运行此诊断脚本" -ForegroundColor White
    }
} catch {
    Write-Host "⚠️  无法执行 esptool，请检查 ESP-IDF 是否正确安装" -ForegroundColor Yellow
}
Write-Host ""

# 5. 常见问题处理建议
Write-Host "【5】故障排除建议" -ForegroundColor Green
Write-Host "如果上面的诊断显示问题，请尝试：" -ForegroundColor White
Write-Host ""
Write-Host "❌ 问题：未检测到 COM 口" -ForegroundColor Red
Write-Host "   ✓ 检查 USB 线是否连接正确" -ForegroundColor Green
Write-Host "   ✓ 尝试使用不同的 USB 端口" -ForegroundColor Green
Write-Host "   ✓ USB 线损断或接触不良" -ForegroundColor Green
Write-Host ""

Write-Host "❌ 问题：COM 口显示但 esptool 检测失败" -ForegroundColor Red
Write-Host "   ✓ 需要进入编程/下载模式（见上面的步骤）" -ForegroundColor Green
Write-Host "   ✓ 重启设备（拔掉USB后重新插入）" -ForegroundColor Green
Write-Host ""

Write-Host "❌ 问题：ClearCommError 权限错误" -ForegroundColor Red
Write-Host "   ✓ USB 驱动问题（CH340/CH341 驱动未安装或需要更新）" -ForegroundColor Green
Write-Host "   ✓ 下载 CH340 驱动：https://www.wch.cn/downloads/ch341ser_exe.html" -ForegroundColor Green
Write-Host "   ✓ 卸载后重新安装驱动" -ForegroundColor Green
Write-Host ""

Write-Host "完成诊断！" -ForegroundColor Cyan
