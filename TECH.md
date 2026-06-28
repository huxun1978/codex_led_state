# Codex LED - 技术文档

## 1. 项目结构

```
Ledlight/
├── PRD.md                           # 产品需求文档
├── TECH.md                          # 技术文档（本文件）
├── README.md                        # 快速入门
├── ESP32-C3开发说明.md               # 开发板详细说明
├── codex_led.bat                    # 手动控制脚本
├── codex_led_auto.bat               # 全自动启动（CDP Monitor + Watch）
├── codex_led_ble.bat                # BLE 试验脚本（不可用）
├── status.txt                       # 状态中转文件
├── firmware/
│   ├── codex_led/                   # USB 串口版固件
│   │   └── codex_led.ino
│   ├── codex_led_wifi/              # WiFi HTTP 版固件（推荐，当前使用）
│   │   └── codex_led_wifi.ino
│   └── codex_led_ble/               # BLE 版固件（ESP32-C3 不支持经典蓝牙 SPP）
│       └── codex_led_ble.ino
└── scripts/
    ├── codex_companion.py           # WiFi HTTP 控制脚本（主要工具）
    ├── codex_monitor.py             # CDP 状态监控脚本
    ├── codex_daemon.py              # 进程守护脚本（实验性）
    ├── codex_bt.py                  # 蓝牙串口尝试（ESP32-C3 不可用）
    ├── codex_ble.py                 # BLE 尝试（Windows 无法扫描）
    └── s.py                         # 状态读写工具
```

## 2. 硬件连接

| 引脚 | 连接 | 说明 |
|------|------|------|
| GPIO3 | WS2812 DIN | 24 颗灯珠数据输入 |
| GPIO9 | BOOT 按键 | 内置上拉，按下切换模式 |
| 3.3V | 开发板供电 | USB 供电 |
| GND | 共地 | 必须连接 |

## 3. 固件说明（codex_led_wifi.ino）

### 3.1 编译配置
- 开发板：ESP32C3 Dev Module
- USB CDC On Boot: Enabled（启用串口输出）
- USB Mode: Hardware CDC and JTAG
- Flash Size: 4MB
- 依赖库：Adafruit NeoPixel, WiFi.h, WebServer.h, ESPmDNS.h

### 3.2 WiFi 配置
```cpp
const char* STA_SSID = "YOUR_WIFI_SSID";   // 家庭 WiFi 名称
const char* STA_PASS = "YOUR_WIFI_PASSWORD";       // WiFi 密码
```

ESP32 优先连接家庭 WiFi（STA 模式），电脑和 ESP32 在同一网络下可正常上网。
如果 STA 连接失败，ESP32 自动启动 AP 热点模式（SSID: Codex-LED, 密码: 12345678）。

### 3.3 HTTP API

| 路径 | 方法 | 说明 |
|------|------|------|
| /idle | GET | 蓝色呼吸灯效 |
| /listen | GET | 白色脉冲灯效 |
| /think | GET | 金色彗星灯效 |
| /work | GET | 绿色扫描灯效 |
| /write | GET | 紫色拖尾灯效 |
| /done | GET | 彩虹旋转灯效（5 秒后自动回 IDLE） |
| /error | GET | 红色闪烁灯效 |
| /off | GET | 关闭所有 LED |
| /bright?val=N | GET | 设置亮度（0-255） |
| /status | GET | 返回 JSON 状态 |
| / | GET | Web 控制页面 |

### 3.4 灯效时间参数

| 模式 | 帧间隔 | 效果说明 |
|------|--------|----------|
| IDLE | 15ms | 正弦波呼吸，蓝色 |
| LISTEN | 15ms | 正弦波呼吸，白色 |
| THINK | 40ms | 金色彗星拖尾（8 颗拖尾） |
| WORK | 30ms | 绿色扫描 + 轨迹残留 |
| WRITE | 60ms | 紫色拖尾衰减 |
| DONE | 25ms | HSV 彩虹旋转 |
| ERROR | 150ms | 红/暗红交替闪烁 |

### 3.5 自动超时
- 非 IDLE/OFF 模式 60 秒无命令自动回到 IDLE
- DONE 模式持续 5 秒后自动回到 IDLE

### 3.6 按键功能
- 短按 BOOT 键（GPIO9）循环切换 8 种灯效模式

## 4. PC 端工具

### 4.1 codex_companion.py — WiFi 控制脚本

主要控制工具，支持 WiFi HTTP 和 USB 串口两种模式。

```bash
# WiFi 模式（默认，推荐）
python scripts\codex_companion.py --wifi think      # 设置思考灯效
python scripts\codex_companion.py --wifi done       # 设置完成灯效
python scripts\codex_companion.py --wifi idle       # 设置空闲灯效
python scripts\codex_companion.py --wifi demo       # 演示所有灯效
python scripts\codex_companion.py --wifi detect     # 检测 ESP32 状态
python scripts\codex_companion.py --wifi interactive # 交互式控制台
python scripts\codex_companion.py --wifi bright 100  # 设置亮度

# 监视模式（配合 Codex 自动使用）
python scripts\codex_companion.py --wifi watch C:\Users\huawei\Documents\Ledlight\status.txt

# 指定 IP 地址
python scripts\codex_companion.py --wifi --ip 192.168.0.18 think
```

- 默认 IP: 192.168.0.18（DHCP 可能变动）
- 支持 mDNS 自动发现（codex-led.local）
- watch 模式每 0.5 秒读取 status.txt 并同步到 ESP32
- 支持多种编码自动识别（utf-8, utf-16, gbk）

### 4.2 codex_monitor.py — CDP 状态监控

通过 Chrome DevTools Protocol（端口 9229）读取 Codex UI 状态。
检测对话文本长度变化来判断 Codex 当前状态。

**工作原理：**
- 通过 WebSocket 连接 CDP（http://127.0.0.1:9229/json）
- 使用 Runtime.evaluate 执行 JS 读取 DOM 文本长度
- 目标元素：`[data-app-action-timeline-scroll]`
- 文本增长 → THINK
- 文本停止增长 2.4 秒以上 → DONE（持续 2 秒）→ IDLE

**轮询间隔：** 0.6 秒

**限制：**
- 需要 Codex 开启 CDP 调试端口（默认开启）
- 只能检测 THINK/DONE/IDLE，无法直接检测 WORK/WRITE/ERROR

### 4.3 codex_daemon.py — 进程守护（实验性）

通过 psutil 监控 hermes-agent 进程活动来判断 WORK 状态。
当 agent 进程活跃时触发 WORK 灯效。
此方案为实验性功能，稳定性不如 CDP 监控。

### 4.4 codex_led_auto.bat — 全自动启动

一键启动两个后台进程：
1. codex_monitor.py — CDP 监控，写入 status.txt
2. codex_companion.py watch — 读取 status.txt，发送 HTTP 命令到 ESP32

```batch
C:\Users\huawei\Documents\Ledlight\codex_led_auto.bat
```

## 5. 数据流

```
Codex UI (CDP:9229)
    │
    ▼
codex_monitor.py ──读取 DOM 文本长度变化──► status.txt (IDLE|THINK|DONE)
    │
    ▼
codex_companion.py (watch 模式) ──每 0.5s 读取 status.txt──► HTTP GET /think ──► ESP32-C3
    │
    ▼
ESP32-C3 ──解析命令──► 切换灯效模式 ──► WS2812 × 24 LED
```

## 6. 故障排查

| 问题 | 原因 | 解决方法 |
|------|------|----------|
| ESP32 无法连接 | WiFi 密码错误或 IP 变动 | 查看串口监视器获取 IP；ping codex-led.local |
| 灯效不跟随 | watch 进程未运行 | 重新运行 codex_led_auto.bat |
| CDP 连接失败 | Codex 未开启调试端口 | 检查 http://127.0.0.1:9229/json |
| 中文乱码 | 文件编码问题 | 使用 utf-8-sig（带 BOM）编码保存 |
| LED 不亮 | 引脚错误或供电不足 | 确认 GPIO3，检查 USB 供电 |
| COM 口被占用 | Arduino IDE 串口监视器未关闭 | 关闭 Arduino IDE 后再运行脚本 |
| IP 地址变动 | DHCP 重新分配 | 通过串口监视器查看新 IP，或使用 mDNS |
| mDNS 不可用 | 防火墙或网络问题 | 直接用 --ip 参数指定 IP 地址 |

## 7. Codex 技能集成

项目已注册为 Codex 技能：`C:\Users\huawei\.codex\skills\codex-led\SKILL.md`

Codex 可在对话中直接调用灯效控制命令来反馈自身状态。

## 8. 依赖清单

### ESP32
- Adafruit NeoPixel（Arduino 库管理器安装）
- ESP32 Arduino Core 2.0.12+

### PC
- Python 3.11+
- websockets 库（CDP 连接）：`pip install websockets`
- pyserial（串口模式，可选）：`pip install pyserial`
- psutil（daemon 模式，可选）：`pip install psutil`

## 9. 已知限制

1. **ESP32-C3 不支持经典蓝牙 SPP**：无法通过蓝牙串口通信，蓝牙方案（codex_bt.py / codex_led_ble.ino）已放弃
2. **Windows BLE 扫描限制**：codex_ble.py 无法在 Windows 下扫描到 ESP32-C3 的 BLE 服务
3. **WiFi 是唯一稳定方案**：配合 mDNS 可解决 IP 变动问题
4. **CDP 只能检测 THINK/DONE/IDLE**：WORK/WRITE/ERROR 需要手动触发或通过其他方式检测
5. **IP 地址 DHCP 变动**：断电重启后 IP 可能变化，需通过串口监视器确认新 IP

## 10. 版本历史

| 版本 | 日期 | 变更 |
|------|------|------|
| v1.0 | 2026-06-20 | 初始版本，USB 串口 + WiFi HTTP |
| v2.0 | 2026-06-27 | 增加 CDP 监控、mDNS、全自动模式 |
