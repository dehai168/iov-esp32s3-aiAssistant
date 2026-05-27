# 配置系统说明

## 设计目标

- 用统一结构体承载 WiFi、AI、UI、音频、LED 配置。
- 默认值与运行时持久化配置解耦。
- 为后续 NVS 存储和配置校验提供稳定接口。

## 当前配置项

- WiFi: `ssid`、`password`、`auto_connect`
- AI: `endpoint`、`api_key`、`model`、`timeout_ms`
- UI: `brightness`、`font_scale`、`animation_fps`
- 音频: `sample_rate_hz`、`mic_gain`、`speaker_volume`
- LED: `red`、`green`、`blue`、`effect_period_ms`
- 系统: `version`、`log_level`

## 现阶段接口

- `app_config_get_default()`: 返回编译期默认配置
- `app_config_validate()`: 对配置边界和值域做基础校验

## 后续演进

- 在 `T012` 引入 NVS 持久化读写
- 在 `T013` 为敏感字段接入加密存储
- 在 UI 配置流程完成后增加运行时修改入口
