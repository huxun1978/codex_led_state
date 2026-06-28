
#!/usr/bin/env python3
"""
Codex LED BLE Companion - PC control via Bluetooth Low Energy
No WiFi needed! Direct BLE connection to ESP32-C3.

Usage:
  python codex_ble.py think        # Send THINK mode
  python codex_ble.py idle         # Send IDLE mode
  python codex_ble.py watch        # Monitor status file + BLE
  python codex_ble.py scan         # Scan for Codex-LED device
"""

import asyncio, sys, os, time
from datetime import datetime

STATUS_FILE = r"C:\Users\huawei\Documents\Ledlight\status.txt"
DEVICE_NAME = "Codex-LED"
SERVICE_UUID = "19B10000-E8F2-537E-4F6C-D104768A1214"
CHAR_WRITE_UUID = "19B10001-E8F2-537E-4F6C-D104768A1214"

async def find_device():
    """Scan for Codex-LED BLE device"""
    from bleak import BleakScanner
    print(f"  Scanning for '{DEVICE_NAME}'...")
    devices = await BleakScanner.discover(timeout=5)
    for d in devices:
        if d.name == DEVICE_NAME:
            print(f"  Found: {d.name} ({d.address})")
            return d.address
    print(f"  Device '{DEVICE_NAME}' not found!")
    return None

async def send_mode(address, mode):
    """Send mode command to ESP32 via BLE"""
    from bleak import BleakClient
    try:
        async with BleakClient(address, timeout=10) as client:
            await client.write_gatt_char(CHAR_WRITE_UUID, mode.encode(), response=True)
            print(f"  [{mode}] OK (BLE)")
            return True
    except Exception as e:
        print(f"  [ERROR] BLE: {e}")
        return False

async def watch_file(address):
    """Monitor status file and send via BLE"""
    print(f"  Watching: {STATUS_FILE}")
    print(f"  BLE Device: {address}")
    print("  Press Ctrl+C to stop\n")

    last = ""
    while True:
        try:
            if os.path.exists(STATUS_FILE):
                with open(STATUS_FILE, 'r', encoding='utf-8') as f:
                    content = f.read().strip().upper()
            else:
                content = ""

            if content != last:
                last = content
                valid = ("IDLE","LISTEN","THINK","WORK","WRITE","DONE","ERROR","OFF")
                if content in valid:
                    ts = datetime.now().strftime("%H:%M:%S")
                    print(f"  [{ts}] {content}", end="", flush=True)
                    await send_mode(address, content)

            await asyncio.sleep(0.5)
        except KeyboardInterrupt:
            print("\n  Stopped")
            await send_mode(address, "IDLE")
            break
        except Exception as e:
            print(f"  Error: {e}")
            await asyncio.sleep(1)

async def main():
    cmd = sys.argv[1] if len(sys.argv) > 1 else "scan"

    if cmd == "scan":
        addr = await find_device()
        if addr:
            print(f"  Use: python codex_ble.py <mode>")

    elif cmd == "watch":
        addr = await find_device()
        if addr:
            await watch_file(addr)

    elif cmd in ("idle","listen","think","work","write","done","error","off"):
        addr = await find_device()
        if addr:
            await send_mode(addr, cmd.upper())

    elif cmd == "demo":
        addr = await find_device()
        if addr:
            for mode in ["idle","listen","think","work","write","done","error","off","idle"]:
                await send_mode(addr, mode.upper())
                await asyncio.sleep(2)

    else:
        print(f"  Usage: python codex_ble.py [scan|watch|idle|think|work|write|done|error|off|demo]")

if __name__ == "__main__":
    asyncio.run(main())
