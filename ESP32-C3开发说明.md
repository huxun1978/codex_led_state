# ESP32-C3 开发板开发说明

> 适用项目：Codex LED — 基于 ESP32-C3 + WS2812 的 24 灯珠状态指示器
> 更新日期：2026-06-20

---

## 目录

1. [硬件概览](#1-硬件概览)
2. [开发环境搭建](#2-开发环境搭建)
3. [项目结构](#3-项目结构)
4. [固件架构](#4-固件架构)
5. [引脚定义](#5-引脚定义)
6. [通信协议](#6-通信协议)
7. [动画系统](#7-动画系统)
8. [烧录与调试](#8-烧录与调试)
9. [WiFi 与 HTTP API](#9-wifi-与-http-api)
10. [PC 配套工具](#10-pc-配套工具)
11. [常见问题](#11-常见问题)
12. [扩展开发指南](#12-扩展开发指南)

---

## 1. 硬件概览

| 组件 | 规格 |
|------|------|
| 主控芯片 | ESP32-C3 (RISC-V 单核 160MHz) |
| Flash | 4MB（典型） |
| LED 灯带 | WS2812 (NeoPixel) × 24 颗 |
| 数据引脚 | **GPIO3** |
| BOOT 按钮 | **GPIO9**（内置上拉） |
| USB 接口 | USB Type-C（内置 USB-Serial JTAG） |
| 供电 | USB 5V |

### ESP32-C3 关键特性

- **RISC-V 32 位单核处理器**，最高 160MHz
- **内置 USB Serial/JTAG 控制器**，无需外置 USB 转串口芯片
- **WiFi 4 (802.11 b/g/n)** 和 **BLE 5.0**
- 400KB SRAM，4MB Flash
- 22 个可编程 GPIO

---

## 2. 开发环境搭建

### 2.1 Arduino IDE 方式（推荐入门）

**步骤：**

1. 下载安装 [Arduino IDE 2.x](https://www.arduino.cc/en/software)

2. 添加 ESP32 开发板支持：
   - 打开 `文件 → 首选项`
   - 在"附加开发板管理器网址"中添加：
     ```
     https://espressif.github.io/arduino-esp32/package_esp32_index.json
     ```
   - 打开 `工具 → 开发板 → 开发板管理器`
   - 搜索 **esp32**，安装 **esp32 by Espressif Systems**（建议 3.x 版本）

3. 安装依赖库：
   - `工具 → 管理库`
   - 搜索并安装 **Adafruit NeoPixel**

4. 选择开发板：
   - `工具 → 开发板 → ESP32 → ESP32C3 Dev Module`
   - Flash Size: 4MB
   - USB CDC On Boot: **Enabled**（启用串口输出）
   - CPU Frequency: 160MHz

### 2.2 ESP-IDF 方式（进阶）

```bash
# Windows PowerShell 安装 ESP-IDF
# 参考官方文档：https://docs.espressif.com/projects/esp-idf/zh_CN/latest/esp32c3/

# 使用离线安装器一键安装
# 下载：https://dl.espressif.com/dl/esp-idf/

# 设置环境（安装后）
. ~/esp/esp-idf/export.ps1

# 编译项目
idf.py set-target esp32c3
idf.py build
idf.py -p COM3 flash monitor
```

### 2.3 VS Code + PlatformIO（推荐）

```ini
; platformio.ini
[env:esp32-c3-devkitm-1]
platform = espressif32
board = esp32-c3-devkitm-1
framework = arduino
monitor_speed = 115200
lib_deps =
    adafruit/Adafruit NeoPixel @ ^1.12.0
```

---

## 3. 项目结构

```
Ledlight/
├── codex_led.bat              # Windows 一键启动脚本
├── README.md                  # 项目说明
├── status.txt                 # 状态文件（Codex 写入状态）
├── firmware/
│   ├── codex_led/             # USB 串口版固件
│   │   └── codex_led.ino
│   └── codex_led_wifi/        # WiFi + HTTP API 版固件
│       └── codex_led_wifi.ino
└── scripts/
    └── codex_companion.py     # PC 端 Python 配套工具
```

| 固件版本 | 通信方式 | 适用场景 |
|----------|----------|----------|
| `codex_led` | USB 串口 | 有线连接 PC，简单直接 |
| `codex_led_wifi` | WiFi (AP/STA) + HTTP | 无线控制，支持 HTTP API |

---

## 4. 固件架构

### 4.1 核心状态机

固件使用**有限状态机 (FSM)** 管理 LED 状态：

```
          ┌─────────┐
          │   OFF   │ ← 关闭所有 LED
          └────┬────┘
               │
          ┌────▼────┐
     ┌───►│  IDLE   │ ◄── 默认状态，蓝色呼吸
     │    └────┬────┘
     │         │
     │    ┌────▼────┐
     │    │ LISTEN  │ ← 白色呼吸，等待输入
     │    └────┬────┘
     │         │
     │    ┌────▼────┐
     │    │ THINK   │ ← 橙黄色追逐光
     │    └────┬────┘
     │         │
     │    ┌────▼────┐
     │    │  WORK   │ ← 绿色扫描
     │    └────┬────┘
     │         │
     │    ┌────▼────┐
     │    │ WRITE   │ ← 紫蓝色写入光
     │    └────┬────┘
     │         │
     │    ┌────▼────┐
     │    │  DONE   │ ← 彩虹庆祝（5 秒后回 IDLE）
     │    └────┬────┘
     │         │
     │    ┌────▼────┐
     │    │ ERROR   │ ← 红色闪烁
     │    └─────────┘
     │
     └── 60 秒无命令自动回 IDLE
```

### 4.2 主循环逻辑

```cpp
void loop() {
    handleSerial();    // 1. 处理串口命令
    handleButton();    // 2. 处理按钮切换
    checkTimeout();    // 3. 检查超时（60 秒无命令 → IDLE）
    renderMode();      // 4. 渲染当前动画
}
```

### 4.3 关键常量

| 常量 | 默认值 | 说明 |
|------|--------|------|
| `DATA_PIN` | 3 | WS2812 数据引脚 |
| `NUM_LEDS` | 24 | LED 灯珠数量 |
| `BUTTON_PIN` | 9 | BOOT 按钮引脚 |
| `BREATH_SPEED` | 8 | 呼吸动画速度 |
| `CHASE_SPEED` | 40 | 追逐动画速度 |
| `SCAN_SPEED` | 30 | 扫描动画速度 |
| `FLASH_SPEED` | 150 | 闪烁动画速度 |
| `COMMAND_TIMEOUT` | 60000 | 命令超时（毫秒） |
| `CELEBRATE_TIME` | 5000 | DONE 庆祝持续时间 |

---

## 5. 引脚定义

### 5.1 Codex LED 项目引脚

```
ESP32-C3 引脚分配
┌──────────────────────────┐
│                      USB │ USB Type-C (5V/Data)
│                          │
│  GPIO3  ────────── LED  │ → WS2812 数据线
│  GPIO9  ──────── BUTTON │ → BOOT 按钮（内置上拉）
│  5V     ────────── VCC  │ → LED 灯带供电
│  GND    ────────── GND  │ → LED 灯带地线
└──────────────────────────┘
```

### 5.2 常用 ESP32-C3 引脚速查

| 引脚 | 功能 | 注意事项 |
|------|------|----------|
| GPIO0~GPIO10 | 通用 IO | — |
| GPIO2 | 板载 LED（部分开发板） | 低电平点亮 |
| GPIO8 | 板载 LED（部分开发板）| RGB LED |
| GPIO9 | BOOT 按钮 | 内置上拉，按下为低电平 |
| GPIO18, GPIO19 | USB D-, D+ | 勿占用 |
| GPIO20, GPIO21 | UART RX, TX | 调试串口 |

### 5.3 适配不同 LED 数量的硬件

修改 `NUM_LEDS` 即可适配不同长度的灯带：

```cpp
#define NUM_LEDS 24  // 改为你的灯珠数量，如 8 / 16 / 32 / 60
```

> **供电注意**：每个 WS2812 灯珠全白最大功耗约 60mA。24 颗全白约 1.44A，USB 供电 (500mA) 下需限制亮度。建议亮度上限 100（约 40%）。

---

## 6. 通信协议

### 6.1 串口协议（codex_led）

- **波特率**：115200
- **数据位**：8
- **停止位**：1
- **校验**：无
- **行尾符**：`\n`

#### 命令列表

| 命令 | 响应 | 说明 |
|------|------|------|
| `IDLE` | `OK: IDLE` | 切换到空闲状态 |
| `LISTEN` | `OK: LISTEN` | 切换到聆听状态 |
| `THINK` | `OK: THINK` | 切换到思考状态 |
| `WORK` | `OK: WORK` | 切换到工作状态 |
| `WRITE` | `OK: WRITE` | 切换到写入状态 |
| `DONE` | `OK: DONE` | 切换到完成状态（5 秒后回 IDLE） |
| `ERROR` | `OK: ERROR` | 切换到错误状态 |
| `OFF` | `OK: OFF` | 关闭所有 LED |
| `BRIGHT:N` | `OK: BRIGHT=N` | 设置亮度（N=0~255） |

#### 测试示例

```powershell
# 使用 PowerShell 直接发送命令
$port = New-Object System.IO.Ports.SerialPort COM3, 115200, None, 8, One
$port.Open()
$port.WriteLine("THINK")
$port.ReadLine()  # 读取响应：OK: THINK
$port.Close()
```

### 6.2 HTTP API（codex_led_wifi）

| 方法 | 路径 | 说明 |
|------|------|------|
| `GET` | `/idle` | 切换到空闲 |
| `GET` | `/listen` | 切换到聆听 |
| `GET` | `/think` | 切换到思考 |
| `GET` | `/work` | 切换到工作 |
| `GET` | `/write` | 切换到写入 |
| `GET` | `/done` | 切换到完成 |
| `GET` | `/error` | 切换到错误 |
| `GET` | `/off` | 关闭 LED |
| `GET` | `/bright?val=128` | 设置亮度 |
| `GET` | `/status` | 返回 JSON 状态 |
| `GET` | `/` | Web 控制面板 |

#### 状态 JSON 响应

```json
{
    "mode": "THINK",
    "brightness": 80,
    "wifi": true,
    "ip": "192.168.0.15"
}
```

---

## 7. 动画系统

### 7.1 各状态动画说明

| 状态 | 动画效果 | 颜色 | 实现方式 |
|------|----------|------|----------|
| IDLE | 整体蓝色呼吸 | 蓝色 (0,0,B) | `sin()` 函数调制亮度 |
| LISTEN | 整体白色呼吸 | 白色 (W,W,W) | `sin()` 函数调制亮度 |
| THINK | 暖色光点追逐 | 橙黄 (255,G,0) | 单点 + 拖尾衰减 |
| WORK | 绿色双向扫描 | 绿色 (0,G,0) | 扫描头 + 轨迹残留 |
| WRITE | 紫蓝色逐个点亮 | 紫蓝 (R,0,B) | 指数衰减尾迹 |
| DONE | 彩虹流动 | 全彩 | 色轮 + 相位偏移 |
| ERROR | 红色闪烁 | 红色 (R,0,0) | 交替亮灭 |
| OFF | 全灭 | 无 | 全部清零 |

### 7.2 自定义动画

要添加新的动画状态，按以下步骤操作：

**第 1 步：添加枚举值**

```cpp
enum CodexMode {
    // ... 现有状态 ...
    MODE_CUSTOM,  // 新增
};
```

**第 2 步：注册到 switch**

```cpp
void renderMode() {
    switch (currentMode) {
        // ... 现有 case ...
        case MODE_CUSTOM: animCustom(); break;
    }
}
```

**第 3 步：编写动画函数**

```cpp
// 示例：呼吸绿色动画
void animCustom() {
    breathPhase += 0.03;
    if (breathPhase > TWO_PI) breathPhase -= TWO_PI;
    uint8_t g = (uint8_t)((sin(breathPhase) * 0.5 + 0.5) * brightness);
    fillAll(strip.Color(0, g, 0));
    strip.show();
    delay(15);
}
```

**第 4 步：添加命令**

```cpp
void processCommand(String cmd) {
    // ... 现有命令 ...
    if (cmd == "CUSTOM") setMode(MODE_CUSTOM);
}
```

### 7.3 调整动画速度

修改 `codex_led.ino` 顶部的速度常量：

```cpp
#define BREATH_SPEED   8    // 调大 → 呼吸更快
#define CHASE_SPEED    40   // 调小 → 追逐更快（注意：这里是延迟毫秒数）
#define SCAN_SPEED     30   // 调小 → 扫描更快
#define FLASH_SPEED    150  // 调小 → 闪烁更快
```

---

## 8. 烧录与调试

### 8.1 通过 Arduino IDE 烧录

1. 用 USB Type-C 线连接 ESP32-C3 到电脑
2. 选择端口：`工具 → 端口 → COMx`
3. 选择开发板：`工具 → 开发板 → ESP32C3 Dev Module`
4. 点击 **上传**（→ 箭头按钮）

### 8.2 通过 esptool 命令行烧录

```bash
# 安装 esptool
pip install esptool

# 擦除 Flash
esptool.py --chip esp32c3 --port COM3 erase_flash

# 烧录固件
esptool.py --chip esp32c3 --port COM3 --baud 921600 write_flash \
  0x00000 codex_led.ino.bin
```

### 8.3 串口调试

```powershell
# 使用 PowerShell 打开串口监视器
$port = New-Object System.IO.Ports.SerialPort COM3, 115200, None, 8, One
$port.Open()
while ($true) {
    if ($port.BytesToRead -gt 0) {
        Write-Host -NoNewline $port.ReadExisting()
    }
}
```

### 8.4 常见烧录问题

| 问题 | 解决方案 |
|------|----------|
| 找不到串口 | 安装 CH343 或 CP210x 驱动；检查 USB 线是否支持数据传输 |
| 烧录失败 "Timed out" | 按住 BOOT 按钮再按一下 RESET，松开 BOOT |
| 烧录后无反应 | 检查 `USB CDC On Boot: Enabled` |
| 串口乱码 | 确认波特率为**115200** |

---

## 9. WiFi 与 HTTP API

### 9.1 WiFi 配置

在 `codex_led_wifi.ino` 中修改：

```cpp
// 连接到你家的 WiFi（STA 模式）
const char* STA_SSID = "YOUR_WIFI_SSID";  // 改为你的 WiFi 名
const char* STA_PASS = "YOUR_WIFI_PASSWORD";     // 改为你的 WiFi 密码

// 备用 AP 热点（STA 连接失败时启用）
const char* AP_SSID = "Codex-LED";
const char* AP_PASS = "12345678";
```

### 9.2 连接模式

```
优先: STA 模式（连接路由器）
      └─ ESP32 分配局域网 IP，电脑在同一网络即可访问
      └─ 优点：电脑不丢掉互联网连接

降级: AP 模式（自建热点）
      └─ ESP32 创建 "Codex-LED" 热点
      └─ 缺点：电脑连上后失去互联网
```

### 9.3 固定 IP 设置

```cpp
// 在 WiFi.begin() 之前添加
IPAddress local_IP(192, 168, 0, 100);
IPAddress gateway(192, 168, 0, 1);
IPAddress subnet(255, 255, 255, 0);
WiFi.config(local_IP, gateway, subnet);
```

---

## 10. PC 配套工具

### 10.1 安装依赖

```bash
pip install pyserial
```

### 10.2 常用命令

```bash
# WiFi 模式（默认）
python scripts/codex_companion.py --wifi think     # 设置思考动画
python scripts/codex_companion.py --wifi done      # 设置完成动画
python scripts/codex_companion.py --wifi interactive  # 交互模式
python scripts/codex_companion.py --wifi demo      # 演示所有动画
python scripts/codex_companion.py --wifi detect    # 检测设备

# USB 串口模式
python scripts/codex_companion.py --serial idle    # 空闲状态
python scripts/codex_companion.py --serial demo    # 演示

# 文件监视模式（配合 Codex）
python scripts/codex_companion.py --wifi watch status.txt
```

### 10.3 配合 Codex AI 使用

在 Codex 中实时显示状态变化：

```bash
# 1. 启动监视
python scripts/codex_companion.py --wifi watch codex_status.txt

# 2. Codex 往文件中写入当前状态
echo THINK > codex_status.txt
echo WORK  > codex_status.txt
echo DONE  > codex_status.txt
```

也可以一键启动：双击 `codex_led.bat`

---

## 11. 常见问题

| 问题 | 原因 | 解决方法 |
|------|------|----------|
| LED 不亮 | 供电不足 / 引脚错误 | 检查 5V 供电，确认 DATA_PIN=3 |
| LED 颜色不对 | 颜色顺序设置错误 | 尝试 `NEO_RGB` 替换 `NEO_GRB` |
| 串口无响应 | 波特率不匹配 | 确认 115200 baud |
| WiFi 连不上 | 密码错误 / 信号弱 | 检查 `STA_SSID` 和 `STA_PASS` |
| HTTP 404 | 路径拼写错误 | 路径区分大小写 |
| 电脑连 AP 后断网 | AP 模式特性 | 优先使用 STA 模式连接路由器 |
| 灯珠部分不亮 | 灯珠损坏或焊接问题 | 替换灯珠或检查焊接 |
| DONE 状态不自动退出 | `CELEBRATE_TIME` 设置 | 默认 5 秒，检查串口输出 |

---

## 12. 扩展开发指南

### 12.1 添加声音反馈

ESP32-C3 支持 PWM 音频输出：

```cpp
#define BUZZER_PIN 4
#define PWM_CHANNEL 0

void playTone(int freq, int duration) {
    ledcSetup(PWM_CHANNEL, freq, 8);
    ledcAttachPin(BUZZER_PIN, PWM_CHANNEL);
    ledcWrite(PWM_CHANNEL, 128);
    delay(duration);
    ledcWrite(PWM_CHANNEL, 0);
}
```

### 12.2 添加 BLE 控制

```cpp
#include <BLEDevice.h>
#include <BLEServer.h>

#define SERVICE_UUID "0000180A-0000-1000-8000-00805F9B34FB"
#define CHAR_UUID    "00002A29-0000-1000-8000-00805F9B34FB"

void setupBLE() {
    BLEDevice::init("Codex-LED");
    BLEServer *pServer = BLEDevice::createServer();
    // ... 添加特征值接收命令
}
```

### 12.3 添加 MQTT 支持

```cpp
#include <PubSubClient.h>

WiFiClient wifiClient;
PubSubClient mqtt(wifiClient);

// 连接 MQTT 代理
mqtt.setServer("broker.emqx.io", 1883);
mqtt.setCallback([](char* topic, byte* payload, unsigned int len) {
    // 解析 payload 中的命令
});
```

### 12.4 多灯带支持

```cpp
#define DATA_PIN_1 3
#define DATA_PIN_2 4
#define NUM_LEDS_PER 24

Adafruit_NeoPixel strip1(NUM_LEDS_PER, DATA_PIN_1, NEO_GRB + NEO_KHZ800);
Adafruit_NeoPixel strip2(NUM_LEDS_PER, DATA_PIN_2, NEO_GRB + NEO_KHZ800);

void setup() {
    strip1.begin();
    strip2.begin();
    // ...
}
```

### 12.5 非阻塞动画（性能优化）

当前动画使用 `delay()`，会阻塞串口和 WiFi 处理。优化方案：

```cpp
// 使用 millis() 替代 delay()
unsigned long lastFrame = 0;
const unsigned long FRAME_INTERVAL = 15;

void animIdleNonBlocking() {
    if (millis() - lastFrame < FRAME_INTERVAL) return;
    lastFrame = millis();
    // ... 渲染代码 ...
}
```

### 12.6 OTA 无线更新

```cpp
#include <ArduinoOTA.h>

void setupOTA() {
    ArduinoOTA.setHostname("codex-led");
    ArduinoOTA.onStart([]() { setMode(MODE_WORK); });
    ArduinoOTA.onEnd([]() { setMode(MODE_DONE); });
    ArduinoOTA.begin();
}

void loop() {
    ArduinoOTA.handle();  // 在主循环中调用
    // ... 其他逻辑 ...
}
```

---

## 附录 A：色轮算法

```cpp
// HSV 色轮 → RGB 转换
uint32_t wheel(byte pos) {
    pos = 255 - pos;
    if (pos < 85)  return strip.Color(255 - pos * 3, 0, pos * 3);
    if (pos < 170) { pos -= 85; return strip.Color(0, pos * 3, 255 - pos * 3); }
    pos -= 170;
    return strip.Color(pos * 3, 255 - pos * 3, 0);
}
```

## 附录 B：物料清单 (BOM)

| 物料 | 规格 | 数量 |
|------|------|------|
| ESP32-C3 开发板 | ESP32-C3-DevKitM-1 或兼容 | 1 |
| WS2812 灯带 | 24 颗/米 或 30 颗/米 | 1 米 |
| USB Type-C 数据线 | 支持数据传输 | 1 |
| 杜邦线 | 母对母 | 3 |
| 5V 电源（可选） | 大功率灯带需独立供电 | 1 |

---

> **版本历史**
> - v1.0 (2026-06-20)：初始版本，覆盖硬件、环境、架构、动画、通信、调试、扩展全流程
