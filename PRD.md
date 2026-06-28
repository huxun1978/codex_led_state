# Codex LED - 产品需求文档 (PRD)

## 产品概述
Codex LED 是基于 ESP32-C3 + 24 颗 WS2812 LED 灯珠的物理状态指示器。
通过 WiFi 局域网与 Codex AI 编程助手联动，实时显示 Codex 的工作状态。

## 目标用户
- Codex AI 编程助手用户
- 希望获得物理反馈的开发者
- 多任务并行时需要直观状态提示的用户

## 核心功能

### F1 - 8 种状态灯效
| 状态 | 灯效 | 触发场景 |
|------|------|---------|
| IDLE | 蓝色呼吸 | 空闲等待 |
| LISTEN | 白色脉冲 | 监听输入 |
| THINK | 金色彗星 | 分析/推理 |
| WORK | 绿色扫描 | 执行命令 |
| WRITE | 紫色拖尾 | 修改文件 |
| DONE | 彩虹旋转 | 任务完成 |
| ERROR | 红色闪烁 | 出错 |
| OFF | 全灭 | 关闭 |

### F2 - WiFi 局域网控制
- ESP32 连接家庭 WiFi 路由器
- 电脑和 ESP32 同一网络，电脑正常上网
- 支持 mDNS 自动发现 (codex-led.local)
- HTTP REST API 控制接口

### F3 - Codex 状态实时监控
- 通过 Chrome DevTools Protocol 读取 Codex UI 状态
- 检测对话文本增长判断 THINK/DONE
- 全自动运行，无需手动干预

### F4 - 手动控制
- Python CLI 命令切换灯效
- 交互式控制台
- 演示模式（自动轮播所有灯效）

## 硬件规格
| 组件 | 规格 |
|------|------|
| 主控 | ESP32-C3 |
| LED | WS2812 x24 |
| 数据引脚 | GPIO3 |
| 按键 | BOOT (GPIO9) |
| 通信 | WiFi 2.4G + HTTP |

## 技术架构
Codex UI (CDP:9229) -> codex_monitor.py -> status.txt
  -> codex_companion.py (watch) -> HTTP API -> ESP32-C3 -> LED

## 用户故事
1. Codex 工作时灯带显示金色旋转，不用看屏幕就知道 AI 在思考
2. Codex 完成时灯带变彩虹，能及时回来查看结果
3. 一键切换不同灯效，适配不同场景

## 非功能需求
- 灯效切换延迟 < 500ms
- ESP32 开机自动连接 WiFi
- 60 秒无操作自动回到 IDLE
- 支持断电重启后自动恢复
