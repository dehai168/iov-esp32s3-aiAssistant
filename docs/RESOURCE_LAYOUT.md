# 资源目录布局说明

本项目约定通过 Micro SD 卡挂载资源目录，根路径默认为 `/sdcard`。

## 推荐目录结构

```text
/sdcard
├── gif/            # 主界面角色动画
├── qr/             # 二维码图片或静态引导图
├── fonts/          # 自定义字体
└── audio/          # 提示音、启动音
```

## 资源命名建议

- `gif/main_character.gif`: 主界面循环动画
- `qr/wifi_setup.png`: WiFi 配网引导图
- `fonts/ui_font.bin`: 自定义 UI 字体
- `audio/boot.wav`: 启动提示音

## 加载策略

- 优先从 SD 卡按需读取，不在启动时一次性装载全部资源。
- 对大文件使用分块读取，避免占满 SRAM。
- 如果资源不存在，调用方应切换到内置占位素材或文本提示。

## 当前实现状态

- 已提供 `res_manager` 路径拼接与资源类型校验骨架。
- 已接入 SD 卡文件读取入口，`res_manager_read_resource()` 会通过 `sdcard_driver` 读取资源。
- 后续仍需补文件大小查询、流式读取和更完整的错误恢复。
