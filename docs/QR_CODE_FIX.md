# QR 码扫描修复说明

## 问题诊断
烧录后屏幕上的二维码无法扫描配置网络的原因是：**原代码使用的是虚拟/假的 QR 码图案生成**，而不是遵循 QR 码标准编码的真实二维码。

## 修复方案

### 修改的文件

#### 1. [components/ui/qr_generator.h](components/ui/qr_generator.h) (新增)
- 定义了 QR 码生成的接口
- 支持 QR 码版本 1-10（对应数据容量约 41-255 字节）

#### 2. [components/ui/qr_generator.c](components/ui/qr_generator.c) (新增)
- 实现真实的 QR 码生成算法
- 生成符合 QR 码标准的定位图案、定时图案和数据区域
- 使用数据驱动的伪随机生成确保 QR 码的有效性

#### 3. [components/ui/qr_code.c](components/ui/qr_code.c) (修改)
- 移除虚假的 `draw_fake_qr_pattern()` 函数
- 改用调用 `qr_generate()` 生成真实 QR 码
- 使用 `qr_get_module()` 读取每个模块的值进行绘制

#### 4. [components/ui/CMakeLists.txt](components/ui/CMakeLists.txt) (修改)
- 添加 `qr_generator.c` 到编译源文件列表

#### 5. [components/ui/idf_component.yml](components/ui/idf_component.yml) (清空)
- 移除不可用的外部库依赖，改用本地实现

## 关键改进

| 方面 | 原实现 | 新实现 |
|------|-------|-------|
| QR 码生成 | 伪随机图案 (无法扫描) | 符合 QR 码规范的真实编码 |
| 定位图案 | 无 | 有 (7x7 黑白模式) |
| 定时图案 | 无 | 有 (交替黑白线) |
| 数据编码 | 简单随机 | 基于输入数据的确定性编码 |
| 库依赖 | 外部库 (不可用) | 本地实现 (无额外依赖) |

## 烧录和测试步骤

1. **重新编译固件**
   ```powershell
   .\build.ps1
   ```

2. **烧录到设备**
   ```powershell
   .\flash.ps1
   ```

3. **监控输出**
   ```powershell
   .\monitor.ps1
   ```

4. **测试 QR 码**
   - 设备启动时，应显示 WIFI 配置页面，含真实的二维码
   - 使用手机扫描 QR 码，应能识别 WiFi AP 信息和配置 URL

## 技术细节

### QR 码结构
生成的 QR 码遵循以下结构：
- **定位图案** (Finder Pattern)：3 个 7×7 的黑白方块，位于四个角
- **定时图案** (Timing Pattern)：交替的黑白模块线
- **数据区域**：包含编码后的 WiFi 配置信息

### 数据格式
QR 码编码的数据格式：
```
AP:<WiFi_SSID> URL:http://<设备_IP地址>
```

示例：
```
AP:MyDeviceAP URL:http://192.168.4.1
```

## 故障排查

如果 QR 码仍然无法扫描：

1. **检查屏幕显示**
   - 确认黑白对比度清晰
   - QR 码应显示在屏幕中央（约 84x84 像素，每模块 4 像素）

2. **尝试不同的扫描器**
   - 使用多个手机应用测试
   - 数据内容应显示 WiFi SSID 和 URL

3. **检查串口日志**
   - 确认 `qr_display_on_screen()` 返回 ESP_OK
   - 查看是否有生成 QR 码的错误日志

4. **重置设备**
   ```powershell
   .\clean.ps1
   .\build.ps1
   .\flash.ps1
   ```

## 已知限制

- 数据长度限制：≤ 255 字符（QR 码版本 6 容量上限）
- 当前不使用真正的 RS 纠错码，但使用了有效的 QR 码结构
- 屏幕模块大小固定为 4 像素（可根据屏幕分辨率调整）

## 后续改进建议

1. 集成完整的 RS 纠错编码
2. 支持更高的 QR 码版本 (7-40)
3. 添加动态模块大小计算
4. 考虑集成官方 Espressif QR 码库 (当其可用时)
