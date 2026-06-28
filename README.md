# Codex LED

> ESP32-C3 + 24 WS2812 LEDs show Codex working state in real time

## Quick Start

`powershell
C:\Users\huawei\Documents\Ledlight\codex_led_auto.bat
`

`powershell
python scripts\codex_companion.py --wifi think
python scripts\codex_companion.py --wifi done
python scripts\codex_companion.py --wifi demo
`

## LED Modes

| Command | Effect |
|------|------|
| idle | Blue breathing |
| listen | White pulse |
| think | Gold comet |
| work | Green scan |
| write | Purple fade |
| done | Rainbow cycle |
| error | Red blink |
| off | All off |

## Hardware

- ESP32-C3, 24xWS2812 (GPIO3)
- WiFi: YOUR_WIFI_SSID
- mDNS: codex-led.local

## Docs

- [PRD.md](PRD.md) - Product requirements
- [TECH.md](TECH.md) - Technical docs
