# WebSocket 连接配置详细报告

## 1. WebSocket 连接的完整 URL 格式和端口号

### 主要端点配置（config_user.h）
```
协议: WSS (Secure WebSocket)
端点: wss://openspeech.bytedance.com/api/v3/realtime/dialogue
端口: 443 (隐含，WSS 默认端口)
```

**定义位置**: [config/config_user.h](config/config_user.h#L9)
```c
#define APP_AI_ENDPOINT "wss://openspeech.bytedance.com/api/v3/realtime/dialogue"
```

说明：本报告中的“当前配置”均以 [config/config_user.h](config/config_user.h#L1) 为准。
如果后续修改了该文件，这里的端点、密钥、模型等配置说明也应同步更新。

### 调用流程

#### 主要调用链:
1. **main.c** → `conversation_manager_init()` → `douyin_init()` → 注册消息回调
2. **douyin_api.c** `douyin_start_session()` 函数中调用 `ws_connect()`

#### douyin_start_session 中的调用（douyin_api.c:194）
```c
ESP_RETURN_ON_ERROR(ws_connect(config->endpoint, &auth), TAG, "websocket connect failed");
```
其中 `config->endpoint` 来自于 API 配置

#### ws_connect 函数定义（websocket_client.c:71）
```c
esp_err_t ws_connect(const char *url, const ws_auth_config_t *auth)
```

---

## 2. 身份验证头部配置

### 完整的认证头部（websocket_client.c:87-95）

WebSocket 客户端设置以下四个必需的头部和一个可选的头部：

#### 必需头部：
1. **X-Api-App-ID**: Bytedance 应用 ID
   - 值: `9046615124`
   - 来源: [config_user.h](config/config_user.h#L11)

2. **X-Api-Access-Key**: API 访问密钥
   - 值: `bb10f9d3-20b3-40fb-b948-3c3082b3b7bb`
   - 来源: [config_user.h](config/config_user.h#L10)

3. **X-Api-Resource-Id**: 资源标识符
   - 值: `volc.speech.dialog`
   - 来源: [config_user.h](config/config_user.h#L12)

4. **X-Api-App-Key**: 应用密钥
   - 值: `PlgvMymc7f3tQnJ6`
   - 来源: [config_user.h](config/config_user.h#L13)

#### 可选头部：
5. **X-Api-Connect-Id**: 连接标识符（可选）
   - 值: `esp32s3-ai-assistant`
   - 来源: [config_user.h](config/config_user.h#L14)
   - 仅在 `auth->connect_id` 不为空且不为空字符串时添加

### 头部构建代码（websocket_client.c:87-95）
```c
int header_len = snprintf(s_headers,
                          sizeof(s_headers),
                          "X-Api-App-ID: %s\r\n"
                          "X-Api-Access-Key: %s\r\n"
                          "X-Api-Resource-Id: %s\r\n"
                          "X-Api-App-Key: %s\r\n"
                          "%s%s%s",
                          auth->app_id,
                          auth->access_key,
                          auth->resource_id,
                          auth->app_key,
                          (auth->connect_id != NULL) && (auth->connect_id[0] != '\0') ? "X-Api-Connect-Id: " : "",
                          (auth->connect_id != NULL) ? auth->connect_id : "",
                          (auth->connect_id != NULL) && (auth->connect_id[0] != '\0') ? "\r\n" : "");
```

### 认证结构体定义（websocket_client.h:13-18）
```c
typedef struct {
    const char *app_id;
    const char *access_key;
    const char *resource_id;
    const char *app_key;
    const char *connect_id;
} ws_auth_config_t;
```

---

## 3. Bytedance WebSocket 特殊头部要求

### 已识别的特殊头部
除了标准 WebSocket 头部外，Bytedance 要求以下特定头部：

| 头部名称 | 说明 | 必需 | 值类型 |
|---------|------|-----|---------|
| `X-Api-App-ID` | Bytedance 应用 ID | ✓ | 数字字符串 |
| `X-Api-Access-Key` | API 访问密钥 (UUID 格式) | ✓ | UUID 字符串 |
| `X-Api-Resource-Id` | 资源标识符 | ✓ | 固定值: `volc.speech.dialog` |
| `X-Api-App-Key` | 应用签名密钥 | ✓ | Base64 或密钥字符串 |
| `X-Api-Connect-Id` | 连接标识符 | ✗ | 自定义字符串 |

### SSL/TLS 配置
根据 WSS 端口和配置：
- **使用全局 CA 存储**: `use_global_ca_store = true`
- **跳过通用名称检查**: `skip_cert_common_name_check = false`（严格验证）
- **证书束附加**: `crt_bundle_attach = esp_crt_bundle_attach`

---

## 4. 超时设置和网络参数配置

### WebSocket 客户端配置（websocket_client.c:107-114）

```c
esp_websocket_client_config_t cfg = {
    .uri = s_state.url,                           // 连接 URL
    .headers = s_headers,                         // 认证头部
    .network_timeout_ms = 10000,                  // 网络超时: 10秒
    .reconnect_timeout_ms = 2000,                 // 重连超时: 2秒
    .task_prio = 5,                               // 任务优先级: 5
    .use_global_ca_store = true,                  // 使用全局 CA 证书存储
    .skip_cert_common_name_check = false,         // 不跳过证书通用名检查
    .crt_bundle_attach = esp_crt_bundle_attach,   // 证书束处理
};
```

### 配置参数详解

| 参数 | 值 | 说明 |
|------|-----|------|
| **network_timeout_ms** | 10000 ms | 网络操作超时时间（10秒） |
| **reconnect_timeout_ms** | 2000 ms | 重新连接的等待时间（2秒） |
| **task_prio** | 5 | FreeRTOS 任务优先级 |
| **heartbeat_ms** | 15000 ms | 心跳检测超时（见状态结构体初始化） |

### 连接建立超时（websocket_client.c:119-123）

连接建立的等待超时时间：
```c
for (uint32_t elapsed_ms = 0U; elapsed_ms < s_state.heartbeat_ms; elapsed_ms += 50U) {
    if (esp_websocket_client_is_connected(s_client)) {
        s_state.connected = true;
        return ESP_OK;
    }
    vTaskDelay(pdMS_TO_TICKS(50U));
}
```
- **心跳超时**: 15000 ms (15秒)
- **轮询间隔**: 50 ms
- 在 15 秒内必须建立连接，否则返回 `ESP_ERR_TIMEOUT`

### API 配置超时（config_user.h:16）
```c
#define APP_AI_TIMEOUT_MS 10000U
```

#### 其他网络参数

**心跳状态配置（websocket_client.c:13-16）**
```c
static websocket_client_state_t s_state = {
    .connected = false,      // 连接状态
    .url = "",              // URL 缓存（最大 192 字节）
    .heartbeat_ms = 15000U, // 心跳间隔
};
```

**接收缓冲配置（websocket_client.c:22）**
```c
static uint8_t s_rx_buffer[4096];  // 4KB 接收缓冲区
```

---

## 5. 日志和调试信息

### 日志标签
所有 WebSocket 相关的日志使用标签：`"websocket_client"`
所有 Douyin API 相关的日志使用标签：`"douyin_api"`

### 关键日志点

#### 连接建立阶段
- **连接成功**: `"websocket connected"` (LOGI)
- **连接失败**: `"websocket error"` (LOGE)
- **连接参数错误**: `"websocket connect failed"` (来自 douyin_api)

#### 数据接收阶段
- **帧过大**: `"websocket frame too large: %d"` (LOGE) - 超过 4096 字节
- **无效消息**: `"drop invalid server frame"` (来自 douyin_api, LOGW)

#### 断开连接
- **正常断开**: `"websocket disconnected"` (LOGW)
- **连接关闭**: `"websocket closed"` (通过 WEBSOCKET_EVENT_CLOSED 事件)

#### Douyin 特定日志
- `"doubao connection started"` - 连接建立
- `"doubao session started"` - 会话启动
- `"doubao session stopped by event %lu"` - 会话停止
- `"doubao connection closed by event %lu"` - 连接关闭
- `"doubao error event %lu: %s"` - 错误事件

### 事件类型
```c
enum {
    DOUYIN_EVENT_START_CONNECTION = 1,     // 连接开始
    DOUYIN_EVENT_FINISH_CONNECTION = 2,    // 连接完成
    DOUYIN_EVENT_START_SESSION = 100,      // 会话开始
    DOUYIN_EVENT_FINISH_SESSION = 102,     // 会话完成
    DOUYIN_EVENT_TASK_REQUEST = 200,       // 任务请求
    DOUYIN_EVENT_TTS_RESPONSE = 352,       // TTS 响应
    DOUYIN_EVENT_TTS_ENDED = 359,          // TTS 结束
    DOUYIN_EVENT_ASR_RESPONSE = 451,       // ASR 响应
    DOUYIN_EVENT_CHAT_RESPONSE = 550,      // 聊天响应
};
```

---

## 6. 完整的连接调用流程

```
main.c (app_main)
    ↓
conversation_manager_init()
    ↓
douyin_init(api_key)
    └─→ ws_set_message_callback(douyin_handle_server_message)
    
[用户触发会话]
    ↓
douyin_start_session()
    ├─→ 获取 ai_config_data_t (endpoint, app_id, api_key 等)
    ├─→ 构建 ws_auth_config_t
    └─→ ws_connect(endpoint, &auth)
        ├─→ 验证参数
        ├─→ 构建认证头部 (X-Api-App-ID, X-Api-Access-Key 等)
        ├─→ esp_websocket_client_init(&cfg)
        ├─→ esp_websocket_register_events()
        ├─→ esp_websocket_client_start()
        └─→ 循环检查连接（15秒超时）

[连接建立后]
    ↓
douyin_send_json_event(DOUYIN_EVENT_START_CONNECTION, "{}")
douyin_send_json_event(DOUYIN_EVENT_START_SESSION, json_config)
    ↓
双向通信：
  - 发送: douyin_send_audio_event() 或 douyin_send_json_event()
  - 接收: douyin_handle_server_message() (通过消息回调)

[断开连接]
    ↓
ws_disconnect()
    ├─→ esp_websocket_client_stop()
    └─→ esp_websocket_client_destroy()
```

---

## 7. 关键文件位置总结

| 功能 | 文件 | 行号 |
|-----|-----|------|
| WebSocket 连接实现 | [components/network/websocket_client.c](components/network/websocket_client.c) | 71-125 |
| WebSocket 头文件定义 | [components/network/include/websocket_client.h](components/network/include/websocket_client.h) | 1-45 |
| Douyin API 实现 | [components/ai_interface/douyin_api.c](components/ai_interface/douyin_api.c) | 1-210 |
| 配置结构体定义 | [config/config.h](config/config.h) | 35-50 |
| API 配置实现 | [components/network/api_config.c](components/network/api_config.c) | 1-45 |
| 用户配置（端点和密钥）| [config/config_user.h](config/config_user.h) | 1-23 |
| 主程序入口 | [main/main.c](main/main.c) | 1-250 |
| 认证结构体 | [components/network/include/websocket_client.h](components/network/include/websocket_client.h) | 13-18 |

---

## 8. 常见问题排查

### 连接失败可能的原因
1. **参数不完整**: app_id, access_key, resource_id, app_key 任何一个为空
2. **端点 URL 错误**: 不是以 `wss://` 开头
3. **网络超时**: 10 秒内无法建立连接
4. **SSL 证书问题**: 全局 CA 存储未正确初始化
5. **头部构建失败**: 头部缓冲区（512 字节）溢出

### 消息接收失败
1. **缓冲区溢出**: 接收到超过 4096 字节的帧
2. **序列化问题**: RTD 消息格式不正确
3. **回调未注册**: `ws_set_message_callback()` 未被调用

### 重连问题
1. **重连超时**: 2 秒内无法恢复连接
2. **心跳超时**: 15 秒内无新数据接收
3. **服务器端点不可达**: 网络问题

