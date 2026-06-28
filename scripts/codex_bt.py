
#!/usr/bin/env python3
"""
Codex LED BT Companion - Control via Bluetooth Serial (SPP)
Shows up as COM port after pairing. Uses pyserial.

Usage:
  python codex_bt.py think          # Send mode
  python codex_bt.py detect         # Find BT COM port
  python codex_bt.py watch          # Monitor status file
"""

import serial, serial.tools.list_ports, sys, os, time
from datetime import datetime

STATUS_FILE = r"C:\Users\huawei\Documents\Ledlight\status.txt"

def find_bt_port():
    """Find the Bluetooth SPP COM port for Codex-LED"""
    ports = serial.tools.list_ports.comports()
    for p in ports:
        desc = (p.description or '').lower()
        if 'bluetooth' in desc or 'codex' in desc.lower():
            return p.device, p.description
    # Fallback: list all ports
    for p in ports:
        if 'standard' not in (p.description or '').lower():
            return p.device, p.description
    return None, None

def send_mode(port, mode):
    try:
        with serial.Serial(port, 115200, timeout=2) as ser:
            ser.write((mode + '\n').encode())
            time.sleep(0.1)
            resp = ser.read(ser.in_waiting or 100).decode('utf-8', errors='ignore').strip()
            if resp:
                print(f'  {resp}')
            return True
    except Exception as e:
        print(f'  [ERROR] {e}')
        return False

def watch_bt(port):
    print(f'  BT Port: {port}')
    print(f'  Watching: {STATUS_FILE}')
    print('  Ctrl+C to stop\n')
    last = ''
    while True:
        try:
            content = ''
            if os.path.exists(STATUS_FILE):
                with open(STATUS_FILE, 'r', encoding='utf-8') as f:
                    content = f.read().strip().upper()
            if content != last:
                last = content
                if content in ('IDLE','LISTEN','THINK','WORK','WRITE','DONE','ERROR','OFF'):
                    ts = datetime.now().strftime('%H:%M:%S')
                    print(f'  [{ts}] {content}', end='', flush=True)
                    send_mode(port, content)
            time.sleep(0.5)
        except KeyboardInterrupt:
            print('\n  Stopped')
            send_mode(port, 'IDLE')
            break
        except Exception as e:
            print(f'  Error: {e}')
            time.sleep(1)

if __name__ == '__main__':
    cmd = sys.argv[1] if len(sys.argv) > 1 else 'detect'
    port, desc = find_bt_port()

    if cmd == 'detect':
        if port:
            print(f'  BT Device: {port} ({desc})')
            send_mode(port, 'IDLE')
        else:
            print('  No Bluetooth COM port found!')
            print('  Make sure:')
            print('  1. ESP32 is powered on')
            print('  2. Windows Bluetooth paired with Codex-LED')
            print('  3. Check Device Manager for COM port')

    elif cmd == 'watch':
        if port:
            watch_bt(port)
        else:
            print('  No BT port found. Pair device first.')

    elif cmd in ('idle','listen','think','work','write','done','error','off'):
        if port:
            send_mode(port, cmd.upper())
        else:
            print('  No BT port found.')

    elif cmd == 'demo':
        if port:
            for m in ['idle','listen','think','work','write','done','error','off','idle']:
                send_mode(port, m.upper())
                time.sleep(2)
