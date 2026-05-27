# 豆包端到端实时语音大模型 API 接入文档

**官方文档**: https://www.volcengine.com/docs/6561/1594356?lang=zh  
**最后更新**: 2026-03-13  
**API版本**: Realtime API v1

---

## 📋 目录

1. [接口功能与模型版本](#接口功能与模型版本)
2. [产品约束](#产品约束)
3. [最佳实践](#最佳实践)
4. [WebSocket连接](#websocket连接)
5. [二进制协议](#二进制协议)
6. [事件定义](#事件定义)
7. [交互流程示例](#交互流程示例)
8. [错误码](#错误码)
9. [版本变更记录](#版本变更记录)

---

## 接口功能与模型版本

### 功能概述

豆包端到端实时语音大模型API（RealtimeAPI）提供：
- 低延迟的语音到语音对话
- 多种输入模式支持（麦克风、文本、录音文件）
- 流式音频交互
- 中文和英语支持
- WebSocket协议连接

### 支持的模型版本

| 功能特性 | O版本 | O2.0版本 | SC版本 | SC2.0版本 |
|---------|------|---------|---------|-----------|
| 基础对话 | ✅ | ✅ | ✅ | ✅ |
| 精品音色 (vv/xiaohe/yunzhou/xiaotian) | ✅ | ✅ | ❌ | ❌ |
| System Prompt配置 | ✅ | ✅ | ✅ | ✅ |
| 克隆音色 (ICL_前缀) | ❌ | ❌ | ✅ | ❌ |
| 克隆音色2.0 (saturn_前缀) | ❌ | ✅ | ❌ | ✅ |
| 唱歌能力 | - | ✅ | - | ✅ |
| 热修复能力 | - | ✅ | - | ✅ |

#### 模型差异

**O版本 vs O2.0版本**:
- 显著提升推理能力与语音理解/生成能力
- 引入合规版权曲库，支持高质量演唱
- 支持音频级热修复

**SC版本 vs SC2.0版本**:
- 增强角色演绎与拟人化表达能力
- 完善角色控制指令体系（支持动作和表情描述）
- 提升音色克隆相似度和稳定性
- 支持音频级热修复

---

## 产品约束

### 音频格式要求

#### 客户端上传音频

**PCM格式（推荐）**:
- 格式: PCM (脉冲编码调制，未压缩)
- 声道: 单声道
- 采样率: 16000 Hz
- 位深: int16
- 字节序: 小端序

```json
{
    "asr": {
        "audio_info": {
            "format": "pcm",
            "sample_rate": 16000,
            "channel": 1
        }
    }
}
```

**Opus格式（支持）**:
- 服务内部会自动转换为PCM进行处理

```json
{
    "asr": {
        "audio_info": {
            "format": "speech_opus",
            "sample_rate": 16000,
            "channel": 1
        }
    }
}
```

#### 服务端返回音频

**OGG-Opus格式（默认）**:
- 兼顾压缩效率与传输性能

**PCM格式（可选）**:
- 32bit位深、24000Hz采样率、单声道、小端序

```json
{
    "tts": {
        "audio_config": {
            "channel": 1,
            "format": "pcm",
            "sample_rate": 24000
        }
    }
}
```

- 16bit位深、24000Hz采样率、单声道、小端序

```json
{
    "tts": {
        "audio_config": {
            "channel": 1,
            "format": "pcm_s16le",
            "sample_rate": 24000
        }
    }
}
```

### 音色支持

#### O版本精品音色（O2.0版本保持不变）

```json
{
    "tts": {
        "speaker": "{{SPEAKER_ID}}"
    }
}
```

| 音色代码 | 描述 | 对应名称 |
|---------|------|---------|
| zh_female_vv_jupiter_bigtts | 活泼灵动的女声 | vv |
| zh_female_xiaohe_jupiter_bigtts | 甜美活泼的女声（台湾口音） | xiaohe |
| zh_male_yunzhou_jupiter_bigtts | 清爽沉稳的男声 | yunzhou |
| zh_male_xiaotian_jupiter_bigtts | 清爽磁性的男声 | xiaotian |

#### SC版本克隆音色（21个官方音色）

**SC版本** (前缀: `ICL_`):
- ICL_zh_female_aojiaonvyou_tob
- ICL_zh_female_bingjiaojiejie_tob
- ... (共21个)

**SC2.0版本** (前缀: `saturn_`):
- saturn_zh_female_aojiaonvyou_tob
- saturn_zh_female_bingjiaojiejie_tob
- ... (共21个)

#### 自定义克隆音色

- 在火山豆包语音控制台开通、上传音频训练
- 购买后分钟级生效（2分钟后可使用）
- 参考克隆音色注册文档

### 限流策略

- **QPM (Query Per Minute)**: 默认60QPM，指每分钟的StartSession事件数量
- **TPM (Tokens Per Minute)**: 默认10000TPM，指一分钟消耗的全部token数量

### 其他限制

- 不同端到端模型版本功能差异明显
- System Prompt配置字段因版本而异
- 端到端模型仅对中文有较好支持

---

## 最佳实践

### 输入模式选择

#### 1. 麦克风实时输入（推荐）

```json
{
    "dialog": {
        "extra": {
            "input_mod": "microphone"
        }
    }
}
```

特点:
- 采用流式输入输出架构
- **推荐每20ms发送一包音频数据**
- 客户端无需额外发送静音片段

#### 2. 麦克风 + 静音按键输入

```json
{
    "dialog": {
        "extra": {
            "input_mod": "keep_alive"
        }
    }
}
```

特点:
- 麦克风正常打开时流式输入
- 麦克风静音时使用keep_alive参数避免超时
- **强烈推荐每20ms发送一包**

#### 3. 按键推送对话模式 (Push-to-Talk)

```json
{
    "dialog": {
        "extra": {
            "input_mod": "push_to_talk"
        }
    }
}
```

特点:
- 按下麦克风按键开始收音
- **强烈推荐每20ms发送一包**
- 此模式无需补充静音

#### 4. 纯文本输入

```json
{
    "dialog": {
        "extra": {
            "input_mod": "text"
        }
    }
}
```

特点:
- 直接以文本形式发起对话
- 服务端自动补充静音片段

#### 5. 录音文件输入

```json
{
    "dialog": {
        "extra": {
            "input_mod": "audio_file"
        }
    }
}
```

特点:
- 支持将录音文件作为输入源
- **强烈推荐发送20ms的音频包，休眠20ms**
- 对于采样率16k、位深int16的PCM音频，20ms = 640字节
- 服务端自动补充静音片段

### 会话复用

- 发送StartSession事件初始化会话
- 发送FinishSession事件后，系统不再返回事件，但WebSocket连接仍可复用
- 若需发起新会话，重新从StartSession开始
- 若不需复用连接，发送FinishConnection事件释放资源

### ChatTTSText事件最佳实践

当判定用户query不需要闲聊内容时，可多次上传文本执行音频合成。

**第一包（start=true）**:
```json
{
    "start": true,
    "content": "今天是",
    "end": false
}
```

**中间包（流式上传）**:
```json
{
    "start": false,
    "content": "星期二。",
    "end": false
}
```

**最后一包（end=true）**:
```json
{
    "start": false,
    "content": "",
    "end": true
}
```

**注意**: 若用户在音频播报过程中发起新query导致中断，且end包尚未发送，无需再下发该end包。

### 外部RAG输入

```json
{
    "external_rag": [
        {
            "title": "文章标题",
            "content": "文章内容"
        }
    ]
}
```

限制: 外部RAG输入整体长度不超过4K个字符

### 性能优化建议

- 推荐在事件optional字段中携带event和session ID，降低开发成本
- 20ms发送一包是最优实践，兼衡延迟和网络效率
- 对于20ms的640字节PCM包，需精确控制发送间隔

---

## WebSocket连接

### 连接端点

```
wss://openspeech.bytedance.com/api/v3/realtime/dialogue
```

说明：当前工程内的默认连接地址以 [config/config_user.h](config/config_user.h#L9) 为准。
如果需要切换 endpoint，应优先修改 [config/config_user.h](config/config_user.h#L9)，再同步更新本说明文档。

（通过WebSocket建立连接）

### 连接头部信息

#### 请求Headers

| Header字段 | 说明 | 是否必须 | 示例值 |
|-----------|------|--------|-------|
| X-Api-App-ID | 火山引擎控制台获取的APP ID | 是 | 123456789 |
| X-Api-Access-Key | 火山引擎控制台获取的Access Token | 是 | your-access-key |
| X-Api-Resource-Id | 固定值，表示调用的服务资源 | 是 | volc.speech.dialog |
| X-Api-App-Key | 固定值 | 是 | PlgvMymc7f3tQnJ6 |
| X-Api-Connect-Id | 用于追踪连接的标志ID | 否 | d1dcd999-9a9e-4ed6-b227-8649e946f6c4 |

#### 响应Headers

| Header字段 | 说明 |
|-----------|------|
| X-Tt-Logid | 服务端返回的日志ID，用于问题定位 |

### 获取认证信息

从火山引擎控制台获取：
1. APP ID（X-Api-App-ID）
2. Access Token（X-Api-Access-Key）

---

## 二进制协议

### 协议结构

豆包API使用二进制协议，消息结构由以下部分组成：

```
[Header(4字节)] + [Optional字段(可选)] + [Payload Size(4字节)] + [Payload(可变长)]
```

### Header结构

**4字节组成**:

| 字节位置 | 字段 | 说明 |
|---------|------|------|
| Byte 0 | Protocol Version | 当前值: 0b0001 (v1) |
| Byte 0 | Header Size | 当前值: 0b0001 (4字节) |
| Byte 1 | Message Type | 消息类型（见下表） |
| Byte 1 | Type Specific Flags | 消息特定标志 |
| Byte 2 | Serialization Method | 序列化方式 |
| Byte 2 | Compression Method | 压缩方式 |
| Byte 3 | Reserved | 保留字段 (0x00) |

### Message Type定义

| 值 | 类型 | 说明 |
|---|------|------|
| 0b0001 | Full-client request | 客户端文本事件 |
| 0b1001 | Full-server response | 服务端文本事件 |
| 0b0010 | Audio-only request | 客户端音频数据 |
| 0b1011 | Audio-only response | 服务端音频数据 |
| 0b1111 | Error information | 服务端错误事件 |

### Serialization Method

| 值 | 说明 |
|---|------|
| 0b0000 | Raw（无特殊序列化，用于二进制音频数据） |
| 0b0001 | JSON（用于文本类型消息） |

### Compression Method

| 值 | 说明 |
|---|------|
| 0b0000 | 无压缩（推荐） |
| 0b0001 | gzip |

### Message Type Specific Flags

**可选字段**（按表格顺序组装）:

| 字段 | 位数 | 说明 | Flag值 |
|------|------|------|--------|
| code | 4 | 错误码（仅错误数据包） | 0b1111 |
| sequence | 4 | 事件序号 | 0b0000: 无 / 0b0001: 非终端 / 0b0010: 最后无序号 / 0b0011: 最后带-1 |
| event | 4 | 预定义事件ID | 0b0100: 携带事件ID |
| connect_id_size | 4 | connect_id长度（仅Connect事件） | - |
| session_id_size | 4 | session_id长度（必须） | - |

### Payload

- **payload_size**: 4字节，表示payload长度
- **payload**: 可变长度，可放音频二进制数据或JSON字符串

#### 错误帧Payload格式

```json
{
    "error": "错误描述信息"
}
```

### 二进制组装示例

**StartConnection事件**:
```
[17 20 16 0 0 0 0 1 0 0 0 2 123 125]
```

**StartSession事件示例**:
```
[17 20 16 0 0 0 0 100 0 0 0 36 
 55 53 97 54 49 50 54 101 45 52 50 55 102 45 52 57 97 49 45 97 50 99 49 45 54 50 49 49 52 51 99 98 57 100 98 51 
 0 0 0 60 
 {JSON payload...}]
```

---

## 事件定义

### 客户端事件

#### 连接类事件

| 事件ID | 事件名 | 说明 | Payload格式 |
|--------|--------|------|----------|
| 1 | StartConnection | 声明创建连接 | {} (JSON) |
| 2 | FinishConnection | 断开连接 | {} (JSON) |

#### 会话类事件

| 事件ID | 事件名 | 说明 | Payload格式 |
|--------|--------|------|----------|
| 100 | StartSession | 创建会话 | JSON |
| 102 | FinishSession | 结束会话 | {} (JSON) |

#### 音频数据事件

| 事件ID | 事件名 | 说明 | Payload格式 |
|--------|--------|------|----------|
| 200 | TaskRequest | 上传音频数据 | 音频二进制数据 |
| 201 | UpdateConfig | 更新会话配置 | JSON |
| 400 | EndASR | 结束音频输入（按键模式） | {} (JSON) |

#### 文本交互事件

| 事件ID | 事件名 | 说明 | Payload格式 |
|--------|--------|------|----------|
| 300 | SayHello | 打招呼文本 | `{"content": "问候内容"}` |
| 500 | ChatTTSText | 文本转语音合成 | JSON（流式） |
| 501 | ChatTextQuery | 文本query | `{"content": "用户输入"}` |
| 502 | ChatRAGText | 外部RAG输入 | `{"external_rag": "RAG内容"}` |

#### 上下文管理事件

| 事件ID | 事件名 | 说明 | 限制 |
|--------|--------|------|------|
| 510 | ConversationCreate | 增加上下文 | 最多20轮(40条)QA |
| 511 | ConversationUpdate | 更新上下文 | 按item_id更新 |
| 512 | ConversationRetrieve | 查询上下文 | 返回最近20轮或指定轮 |
| 513 | ConversationTruncate | 截断上下文 | 仅2.0版本 |
| 514 | ConversationDelete | 删除上下文 | 按对话轮删除 |
| 515 | ClientInterrupt | 客户端打断 | 按键模式下打断响应 |

### StartSession事件详解

```json
{
    "dialog": {
        "bot_name": "豆包",
        "system_role": "你是一个AI助手",
        "speaking_style": "热情友好",
        "dialog_id": "对话ID（用于接续前次对话）",
        "location": {
            "longitude": 120.123,
            "latitude": 30.456,
            "city": "杭州"
        },
        "extra": {
            "input_mod": "microphone",  // 输入模式
            "model": "1.2.1.1",         // 模型版本
            "enable_music": false
        }
    },
    "asr": {
        "audio_info": {
            "format": "pcm",
            "sample_rate": 16000,
            "channel": 1
        },
        "extra": {
            "enable_hotword": false,
            "vad_aggressive": 0
        }
    },
    "tts": {
        "speaker": "zh_female_vv_jupiter_bigtts",
        "audio_config": {
            "format": "ogg_opus",
            "sample_rate": 24000,
            "channel": 1
        },
        "speech_rate": 0,      // [-50, 100]，仅2.0版本
        "loudness_rate": 0,    // [-50, 100]，仅2.0版本
        "extra": {}
    },
    "character_manifest": "角色描述信息"  // SC版本特定
}
```

#### StartSession关键参数

| 参数 | 含义 | 说明 |
|------|------|------|
| dialog_id | 对话ID | 用于接续最近的对话，增加模型智能度 |
| model | 模型版本 | 如 "1.2.1.1" |
| input_mod | 输入模式 | microphone/text/audio_file/push_to_talk/keep_alive |
| speaker | 音色 | 根据模型版本选择 |
| speech_rate | 语速 | [-50, 100]，默认0，仅2.0版本 |
| loudness_rate | 音量 | [-50, 100]，默认0，仅2.0版本 |
| end_smooth_window_ms | 停止说话时间 | 默认1500ms，范围[500ms, 50s] |
| enable_custom_vad | 自定义VAD | true/false，默认false |

### 服务端事件

#### 连接生命周期事件

| 事件ID | 事件名 | 说明 | Payload |
|--------|--------|------|----------|
| 50 | ConnectionStarted | 连接成功 | {} |
| 51 | ConnectionFailed | 连接失败 | `{"error": "错误信息"}` |
| 52 | ConnectionFinished | 连接结束 | {} |

#### 会话生命周期事件

| 事件ID | 事件名 | 说明 | Payload |
|--------|--------|------|----------|
| 150 | SessionStarted | 会话启动成功 | `{"dialog_id": "对话ID"}` |
| 152 | SessionFinished | 会话结束 | {} |
| 153 | SessionFailed | 会话失败 | `{"error": "错误信息"}` |
| 154 | UsageResponse | 用量信息 | `{"usage": {...}}` |

#### 配置应答事件

| 事件ID | 事件名 | 说明 | Payload |
|--------|--------|------|----------|
| 251 | ConfigUpdated | 配置更新确认 | {} |

#### 语音合成事件

| 事件ID | 事件名 | 说明 | Payload |
|--------|--------|------|----------|
| 350 | TTSSentenceStart | 合成音频起始 | JSON（包含tts_type, text等） |
| 351 | TTSSentenceEnd | 合成音频句尾 | JSON|
| 352 | TTSResponse | 音频数据 | 二进制音频数据 |
| 359 | TTSEnded | 合成结束 | JSON（可含status_code） |

#### 语音识别事件

| 事件ID | 事件名 | 说明 | Payload |
|--------|--------|------|----------|
| 450 | ASRInfo | 识别首字 | `{"question_id": "..."}` |
| 451 | ASRResponse | 识别文本 | `{"results": [{"text": "...", "is_interim": true/false}]}` |
| 459 | ASREnded | 识别结束 | {} |

#### 对话回复事件

| 事件ID | 事件名 | 说明 | Payload |
|--------|--------|------|----------|
| 550 | ChatResponse | 模型文本回复 | `{"content": "...", "question_id": "...", "reply_id": "..."}` |
| 553 | ChatTextQueryConfirmed | 文本query确认 | `{"question_id": "..."}` |
| 559 | ChatEnded | 回复完成 | JSON |

#### 上下文管理事件

| 事件ID | 事件名 | 说明 |
|--------|--------|------|
| 567 | ConversationCreated | 上下文创建成功 |
| 568 | ConversationUpdated | 上下文更新完成 |
| 569 | ConversationRetrieved | 上下文查询结果 |
| 570 | ConversationTruncated | 上下文截断完成 |
| 571 | ConversationDeleted | 上下文删除完成 |

#### 错误事件

| 事件ID | 事件名 | 说明 |
|--------|--------|------|
| 599 | DialogCommonError | 通话过程错误 |

---

## 交互流程示例

### 1. 基础音频对话流程

```
客户端                          服务端
  |                              |
  |---> StartConnection -------->|
  |<----- ConnectionStarted ------|
  |                              |
  |---> StartSession ----------->|
  |<----- SessionStarted ---------|
  |                              |
  |---> TaskRequest(音频) ------>|
  |<----- ASRInfo --------------- (首字返回，用于打断)
  |<----- ASRResponse ----------- (逐字返回)
  |<----- ASREnded -------------- (识别结束)
  |                              |
  |<----- TTSSentenceStart ------|
  |<----- TTSResponse(音频数据) --|
  |<----- TTSResponse(音频数据) --|
  |<----- TTSSentenceEnd --------|
  |<----- TTSEnded ------------- (合成结束)
  |                              |
  |---> FinishSession -------->|
  |<----- SessionFinished -------|
```

### 2. 文本输入流程

```
客户端                          服务端
  |                              |
  |---> StartSession ----------->|
  |<----- SessionStarted ---------|
  |                              |
  |---> ChatTextQuery(文本) ---->|
  |<----- ChatTextQueryConfirmed-|
  |<----- ChatResponse (流式文本)|
  |<----- TTSResponse (音频流) --|
  |                              |
```

### 3. ChatTTSText合成流程

```
客户端                          服务端
  |                              |
  |---> ChatTTSText(start=true)-->|
  |---> ChatTTSText(content) ---->|
  |---> ChatTTSText(end=true) --->|
  |<----- TTSSentenceStart ------|
  |<----- TTSResponse(音频数据) --|
  |<----- TTSEnded -------------|
```

### 4. 外部RAG输入流程

```
客户端                          服务端
  |                              |
  |---> ChatRAGText(rag_content)>|
  |<----- ChatResponse (总结文本)|
  |<----- TTSResponse (音频流) --|
  |                              |
```

### 5. 上下文管理流程

```
// 增加上下文（最多20轮QA）
客户端---> ConversationCreate ----> 服务端
客户端<--- ConversationCreated ---- 服务端

// 更新上下文
客户端---> ConversationUpdate -----> 服务端
客户端<--- ConversationUpdated ---- 服务端

// 查询上下文
客户端---> ConversationRetrieve ---> 服务端
客户端<--- ConversationRetrieved --- 服务端

// 删除上下文
客户端---> ConversationDelete ------> 服务端
客户端<--- ConversationDeleted ---- 服务端
```

---

## 错误码

### 常见错误码

| 错误码 | 说明 | 解决方案 |
|--------|------|---------|
| 42000020 | StartSession事件的asr.extra为空 | 检查StartSession事件中asr.extra配置 |
| 42000021 | StartSession事件的tts.extra为空 | 检查StartSession事件中tts.extra配置 |
| 42000022 | enable_music字段与模型版本不兼配 | 仅版本1.2.1.1支持enable_music=true |
| 45000003 | 异常静音，超过10分钟无交互 | 服务端释放连接，需重新StartSession |
| 50000000 | AudioQueryError | 模型推理出错，重试或检查输入 |
| 52000011 | AudioChatRecvTimeoutError | 接收超时，检查网络 |
| 52000016 | AudioTTSIdleTimeoutError | TTS处理超时 |
| 52000022 | AudioChatError | 模型处理错误 |
| 52000035 | S2SQueryConnectError | 连接错误 |
| 52000042 | DialogAudioIdleTimeoutError | 音频空闲超时，建议设置input_mod="keep_alive" |
| 50700000 | CallWithTimeout: stream recv timeout | 流接收超时 |
| ClientError:InvalidSpeaker | 音色与模型版本不匹配 | 检查speaker参数与model版本对应关系 |
| ContextCanceled | 未正常发送FinishSession | 强烈推荐发送FinishSession后再断开连接 |

### YAML配置错误

| 错误信息 | 原因 | 解决方案 |
|---------|------|---------|
| found unknown escape character | speaking_style或system_role包含非法字符 | 检查这些字段是否有转义符问题 |

---

## 版本变更记录

### 2026年变更

| 日期 | 变更内容 |
|------|---------|
| 2026.03.07 | O2.0版本支持复刻音色；支持用户query退出机制 |
| 2026.02.26 | 支持基于客户端实际播报进度进行上下文对齐 |
| 2026.01.15 | 支持ASR识别链路热词和替换词配置 |
| 2026.01.05 | 支持通话过程中更新SP相关配置 |

### 2025年重要变更

| 日期 | 变更内容 |
|------|---------|
| 2025.12.17 | O/SC版本升级到2.0；支持Opus音频上传 |
| 2025.11.27 | 支持初始化上下文和上下文增删改查 |
| 2025.11.24 | 提供Java示例 |
| 2025.10.28 | ASRInfo增加question_id字段；TTSSentenceStart增加question_id和reply_id |
| 2025.10.10 | 支持流式和非流式二遍识别模式 |
| 2025.09.23 | 放开Prompt长度限制 |
| 2025.09.22 | 支持自定义VAD参数；SC版本支持内置联网和外部RAG |
| 2025.09.11 | O版本支持外部RAG输入 |
| 2025.09.09 | SC版本支持角色扮演和声音复刻 |
| 2025.09.05 | 支持纯文本模式 |
| 2025.08.27 | 支持文本query与端到端模型交互 |
| 2025.08.20 | 放开用户说话停止时间参数 |
| 2025.08.13 | 支持内置联网开关；支持返回用量信息 |
| 2025.08.06 | 支持录音文件输入；支持多音色；支持两种PCM位深 |
| 2025.08.01 | 支持自定义PCM位深和多发音人 |
| 2025.07.14 | 支持自定义审核命中回复话术 |
| 2025.07.03 | 开放模型人设配置；增加SayHello/ChatTTSText事件示例 |
| 2025.07.01 | ChatTTSText需在ASREnded后发送 |
| 2025.06.25 | Go示例开放模型人设配置 |
| 2025.06.10 | 更新用户query打断逻辑 |
| 2025.06.05 | 更新连接断开逻辑 |
| 2025.06.03 | 发布Python示例 |
| 2025.05.30 | 更新协议说明；新增PCM保存示例 |
| 2025.05.28 | 修复录音上传性能问题 |

---

## 快速开始

### 环境准备

1. **获取认证信息**
   - 火山引擎控制台获取APP ID
   - 获取Access Token

2. **依赖安装**

   **Go版本**:
   ```bash
   brew install portaudio      # macOS
   sudo apt-get install portaudio19-dev  # Debian/Ubuntu
   sudo yum install -y portaudio portaudio-devel  # CentOS
   ```

   **Python版本**:
   ```bash
   pip install websocket-client
   ```

   **Java版本**:
   ```bash
   # Maven或Gradle依赖
   ```

### 快速测试

1. 下载官方realtime_dialog.zip示例
2. 配置认证信息（APP_ID, ACCESS_KEY）
3. 运行示例

   ```bash
   # Go
   go run . -v=0

   # Python
   python main.py
   ```

---

## 参考资源

- **官方文档**: https://www.volcengine.com/docs/6561/1594356?lang=zh
- **示例代码**: 官方提供 Python/Go/Java 示例 (realtime_dialog.zip)
- **控制台**: https://console.volcengine.com/
- **产品简介**: https://www.volcengine.com/docs/6561/1594360

---

**文档完成时间**: 2026-03-18  
**维护状态**: 持续同步官方文档  
**最后更新**: 2026-03-13 (官方更新时间)
