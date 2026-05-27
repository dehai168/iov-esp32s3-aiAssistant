# WebSocket TLS 握手失败修复 - 系统时间同步

## 问题描述

TLS 握手在中途失败，错误代码 `-0x7280`：

```
E (37843) esp-tls-mbedtls: mbedtls_ssl_handshake returned -0x7280
E (37843) esp-tls: Failed to open new connection
E (37853) websocket_client: esp_transport_connect() failed with -1, 
          transport_error=ESP_ERR_MBEDTLS_SSL_HANDSHAKE_FAILED, tls_error_code=29312
```

## 根本原因

**系统时间未同步** 导致 SSL/TLS 证书时间验证失败：

1. sdkconfig 中启用了 SNTP（简单网络时间协议）
2. **但代码中从未调用 SNTP 初始化函数**
3. 导致设备时间为默认值（通常是 1970-01-01）
4. SSL/TLS 验证证书时时间检查失败 → 握手失败

## 修复方案

### 1. WiFi 连接成功时启动 SNTP

**修改文件：** [components/network/wifi_manager.c](components/network/wifi_manager.c)

**步骤 1：添加头文件**
```c
#include <time.h>
#include "esp_netif_sntp.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
```

**步骤 2：在 IP_EVENT_STA_GOT_IP 事件处理中启动 SNTP**
```c
} else if ((event_base == IP_EVENT) && (event_id == IP_EVENT_STA_GOT_IP)) {
    // ... 现有代码 ...
    
    // 启动时间同步（TLS 握手需要准确的系统时间）
    esp_sntp_config_t sntp_config = ESP_NETIF_SNTP_DEFAULT_CONFIG("pool.ntp.org");
    sntp_config.smooth_sync = true;
    esp_netif_sntp_init(&sntp_config);
    ESP_LOGI(TAG, "SNTP initialization started");
    
    wifi_publish_status_event();
}
```

### 2. WebSocket 连接前等待时间同步

**修改文件：** [components/ai_interface/douyin_api.c](components/ai_interface/douyin_api.c)

**步骤 1：添加头文件**
```c
#include <time.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
```

**步骤 2：在 douyin_start_session() 中等待时间同步**
```c
esp_err_t douyin_start_session(void)
{
    // ... 参数验证代码 ...
    
    // 等待时间同步，TLS 握手需要准确的时间
    time_t now = time(NULL);
    int retry_count = 0;
    while ((now < 86400) && (retry_count < 100)) {  // time(NULL) < 1 day = 未同步
        vTaskDelay(pdMS_TO_TICKS(500));
        now = time(NULL);
        retry_count++;
    }
    if (now < 86400) {
        ESP_LOGW(TAG, "System time may not be synchronized, continuing anyway");
    } else {
        ESP_LOGI(TAG, "System time synchronized: %ld", now);
    }
    
    ESP_RETURN_ON_ERROR(ws_connect(config->endpoint, &auth), TAG, "websocket connect failed");
    // ... 后续代码 ...
}
```

## 工作原理

### SNTP 初始化流程

```
WiFi 连接成功
    ↓
获得 IP 地址 (IP_EVENT_STA_GOT_IP)
    ↓
启动 SNTP 客户端
    ├─ 向 pool.ntp.org 发送时间请求
    ├─ 接收 NTP 服务器的时间戳
    └─ 同步设备系统时间
    ↓
time(NULL) 从 1970 变为当前真实时间
    ↓
WebSocket 连接前等待确认时间已同步
    ↓
TLS 握手时证书时间验证成功 ✅
```

### 时间验证逻辑

```c
time_t now = time(NULL);
// time() < 86400 (1970-01-01 00:00:00 + 1 天)
//     ↓
//   时间未同步 (仍在 1970)
//
// time() >= 86400
//     ↓
//   时间已同步 (已到合理的当前时间)
```

## 编译和烧录

```powershell
# 编译（已完成 ✅）
# 固件大小：0x10cae0 bytes (65% 分区空闲)

# 烧录到设备
.\flash.ps1

# 监控日志
.\monitor.ps1
```

## 预期日志输出

### 修复前（失败）
```
I (3083) wifi_manager: Connected to WiFi
E (37843) esp-tls-mbedtls: mbedtls_ssl_handshake returned -0x7280
E (37843) esp-tls: Failed to open new connection
E (37843) websocket_client: websocket error
```

### 修复后（成功）
```
I (3083) wifi_manager: Connected to WiFi
I (3093) wifi_manager: SNTP initialization started              ← 新增
I (8053) esp-x509-crt-bundle: Certificate validated              
I (xxxxx) douyin_api: System time synchronized: 1711270000      ← 新增，时间同步完成
I (xxxxx) websocket_client: websocket connected                  ← 成功！
```

## 关键时间戳含义

| time(NULL) 值 | 对应时间 | 含义 |
|---------------|---------|------|
| 0-86400 | 1970-01-01 | ❌ 时间未同步 |
| 86400-1704067200 | 1970-1972 | ❌ 仍然太旧 |
| 1704067200+ | 2024-01-01 及以后 | ✅ 时间同步完成 |

## sdkconfig 中的 SNTP 配置

✅ 项目已启用的配置：
```bash
CONFIG_LWIP_SNTP=y
CONFIG_LWIP_SNTP_MAX_SERVERS=1
CONFIG_LWIP_SNTP_STARTUP_DELAY=y
CONFIG_LWIP_SNTP_UPDATE_DELAY=3600000 (每小时更新)
CONFIG_LWIP_SNTP_MAXIMUM_STARTUP_DELAY=5000 (等待 5 秒)
```

## 故障排查

### 仍然失败？

1. **检查 NTP 服务器可达性**
   ```c
   // 可用的 NTP 服务器列表
   // "pool.ntp.org"
   // "cn.pool.ntp.org"
   // "time.nist.gov"
   // "time.google.com"
   ```

2. **检查 WiFi 连接质量**
   - 弱 WiFi 信号可能导致 NTP 请求超时
   - 尝试靠近路由器

3. **增加等待时间**
   如果网络较慢，在 douyin_api.c 中增加重试次数：
   ```c
   while ((now < 86400) && (retry_count < 200)) {  // 从 100 改为 200
       ...
   }
   ```

4. **验证 NTP 是否启动**
   在日志中查找：`SNTP initialization started`

5. **临时使用硬编码时间**（用于调试）
   ```c
   struct timeval tv;
   tv.tv_sec = 1711270000;  // 某个固定时间戳
   tv.tv_usec = 0;
   settimeofday(&tv, NULL);
   ```

## 性能影响

| 指标 | 影响 |
|------|------|
| 首次连接时间 | +1-5 秒（NTP 同步） |
| CPU 占用 | 轻微增加（SNTP 后台任务） |
| 内存占用 | +~2KB |
| 电源消耗 | 可忽略不计 |

## 相关文档

- [RFC 4330 - SNTP 4 协议](https://tools.ietf.org/html/rfc4330)
- [ESP-IDF SNTP 文档](https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/api-reference/system/system_time.html#sntp-time-synchronization)
- [mbedTLS 证书验证](https://tls.mbed.org/kb/how-to/enable-ssl-connections-with-certificate-verification)

