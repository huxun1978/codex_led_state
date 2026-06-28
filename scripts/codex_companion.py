
#!/usr/bin/env python3
"""
Codex LED Companion v2.0 - PC?????
?? USB?? ? WiFi HTTP ??????

??:
  # WiFi?? (??, ????)
  python codex_companion.py --wifi think
  python codex_companion.py --wifi done
  python codex_companion.py --wifi watch codex_status.txt

  # USB????
  python codex_companion.py think
  python codex_companion.py interactive

  # ?? & ??
  python codex_companion.py --wifi demo
  python codex_companion.py detect
"""

import serial
import serial.tools.list_ports
import sys
import time
import os
import argparse
import urllib.request
import urllib.error
import json

VID_PID_PATTERNS = ["303A", "10C4", "1A86", "0403"]
BAUD_RATE = 115200
DEFAULT_WIFI_IP = "192.168.0.18"
HTTP_TIMEOUT = 3

# ===================== WiFi HTTP ?? =====================

def resolve_mdns(hostname='codex-led.local'):
    """Try to resolve ESP32 via mDNS"""
    try:
        import socket
        return socket.gethostbyname(hostname)
    except:
        return None

def http_command(ip, command, verbose=True):
    """??HTTP GET?????ESP32"""
    url = f"http://{ip}/{command.lower()}"
    try:
        req = urllib.request.Request(url)
        resp = urllib.request.urlopen(req, timeout=HTTP_TIMEOUT)
        result = resp.read().decode("utf-8").strip()
        if verbose:
            print(f"  [{command}] {result}")
        return True
    except urllib.error.URLError as e:
        print(f"  [ERROR] ????ESP32 ({ip}): {e.reason}")
        return False
    except Exception as e:
        print(f"  [ERROR] {e}")
        return False

def http_get_status(ip):
    """??????"""
    try:
        url = f"http://{ip}/status"
        resp = urllib.request.urlopen(url, timeout=HTTP_TIMEOUT)
        data = json.loads(resp.read().decode("utf-8"))
        return data
    except:
        return None

def http_interactive(ip):
    """WiFi????"""
    print(f"\n  Codex LED ???? (WiFi: {ip})")
    print("  ?????????????????????????????????")
    print("  ??: idle | listen | think | work | write | done | error | off")
    print("       bright <0-255> | status | demo | help | quit")
    print()
    while True:
        try:
            cmd = input("  codex> ").strip()
            if not cmd:
                continue
            if cmd.lower() in ("quit", "exit", "q"):
                print("  ???")
                break
            if cmd.lower() == "help":
                print("  ??: idle, listen, think, work, write, done, error, off, bright:N, status, demo, quit")
                continue
            if cmd.lower() == "status":
                s = http_get_status(ip)
                if s:
                    print(f"  ??: {s.get('mode','?')}  ??: {s.get('brightness','?')}")
                else:
                    print("  ??????")
                continue
            if cmd.lower().startswith("bright "):
                val = cmd.split()[1]
                http_command(ip, f"bright?val={val}")
                continue
            if cmd.lower() == "demo":
                demo_wifi(ip)
                continue
            http_command(ip, cmd)
        except KeyboardInterrupt:
            print("\n  ???")
            break

def demo_wifi(ip):
    """WiFi??????"""
    modes = [
        ("off", 0.5), ("idle", 2.0), ("listen", 2.0),
        ("think", 3.0), ("work", 3.0), ("write", 3.0),
        ("done", 5.0), ("error", 2.0), ("idle", 1.0),
    ]
    print("\n  ????????...\n")
    for mode_name, duration in modes:
        print(f"  [{mode_name.upper()}] ", end="", flush=True)
        http_command(ip, mode_name, verbose=False)
        print("OK")
        time.sleep(duration)
    print("\n  ?????")

def watch_http(ip, filepath):
    """HTTP????????????WiFi????"""
    print(f"  ????: {filepath}")
    print(f"  ESP32 IP: {ip}")
    print("  ? Ctrl+C ????\n")
    print("  ??: ?????????????????:")
    print(f"    echo THINK > {filepath}")
    print(f"    echo WORK  > {filepath}")
    print(f"    echo DONE  > {filepath}")
    print()

    last_content = ""
    while True:
        try:
            if os.path.exists(filepath):
                content = ""
                for enc in ['utf-8', 'utf-16-le', 'utf-16', 'gbk']:
                    try:
                        with open(filepath, 'r', encoding=enc) as f:
                            content = f.read().strip().upper()
                        break
                    except (UnicodeDecodeError, UnicodeError):
                        continue
            else:
                content = ""

            if content != last_content:
                last_content = content
                valid = ("IDLE","LISTEN","THINK","WORK","WRITE","DONE","ERROR","OFF")
                if content in valid:
                    ts = time.strftime("%H:%M:%S")
                    print(f"  [{ts}] {content} -> ", end="", flush=True)
                    http_command(ip, content, verbose=False)
                    print("OK")
                elif content:
                    print(f"  [{time.strftime('%H:%M:%S')}] ????: {content}")

            time.sleep(0.5)
        except KeyboardInterrupt:
            print("\n  ?????")
            http_command(ip, "idle", verbose=False)
            break
        except Exception as e:
            print(f"  ??: {e}")
            time.sleep(1)

# ===================== USB ???? =====================

def find_esp32_port():
    ports = serial.tools.list_ports.comports()
    for port in ports:
        if port.vid is not None:
            if f"{port.vid:04X}" in VID_PID_PATTERNS:
                return port.device
            if any(kw in port.description.lower() for kw in ["serial", "cp210", "ch340", "esp", "wchusb"]):
                return port.device
    for port in ports:
        return port.device
    return None

def send_serial(port_name, command):
    try:
        with serial.Serial(port_name, BAUD_RATE, timeout=2.0) as ser:
            ser.write((command + "\n").encode("utf-8"))
            time.sleep(0.05)
            resp = ser.read(ser.in_waiting or 100).decode("utf-8", errors="ignore").strip()
            if resp:
                for line in resp.split("\n"):
                    if line.strip():
                        print(f"  {line.strip()}")
            return True
    except serial.SerialException as e:
        print(f"  [ERROR] ??????: {e}")
        return False

def serial_interactive(port):
    print(f"\n  Codex LED ???? (??: {port})")
    print("  ????????????????????????????????")
    print("  ??: idle | listen | think | work | write | done | error | off")
    print("       bright <0-255> | demo | help | quit")
    print()
    while True:
        try:
            cmd = input("  codex> ").strip()
            if not cmd: continue
            if cmd.lower() in ("quit", "exit", "q"): break
            if cmd.lower() == "help":
                print("  ??: idle, listen, think, work, write, done, error, off, bright:N, demo, quit")
                continue
            if cmd.lower().startswith("bright "):
                send_serial(port, f"BRIGHT:{cmd.split()[1]}")
                continue
            send_serial(port, cmd.upper())
        except KeyboardInterrupt:
            print("\n  ???")
            break

def serial_demo(port):
    modes = [("OFF",0.5),("IDLE",2),("LISTEN",2),("THINK",3),("WORK",3),("WRITE",3),("DONE",5),("ERROR",2),("IDLE",1)]
    print("\n  ????????...\n")
    for mode_name, duration in modes:
        print(f"  [{mode_name}] ", end="", flush=True)
        send_serial(port, mode_name)
        time.sleep(duration)
    print("\n  ?????")

# ===================== ??? =====================

def main():
    parser = argparse.ArgumentParser(
        description="Codex LED Companion v2.0 - ESP32-C3 LED?????",
        formatter_class=argparse.RawDescriptionHelpFormatter,
        epilog="""
??:
  %(prog)s --wifi think        WiFi??: ????
  %(prog)s --wifi done         WiFi??: ????
  %(prog)s --wifi watch status.txt   ??????
  %(prog)s --wifi interactive  WiFi????
  %(prog)s --wifi demo         ??????
  %(prog)s idle                USB????
  %(prog)s detect              ????
        """
    )
    parser.add_argument("command", nargs="?", default="detect",
                        help="??: idle, listen, think, work, write, done, error, off, interactive, demo, detect, watch")
    parser.add_argument("arg", nargs="?", default=None,
                        help="????: brightness? ? watch?????")
    parser.add_argument("-w", "--wifi", action="store_true",
                        help="??WiFi HTTP?? (??)")
    parser.add_argument("-s", "--serial", action="store_true",
                        help="??USB????")
    parser.add_argument("-i", "--ip", default=None,
                        help=f"ESP32?IP?? (??: {DEFAULT_WIFI_IP})")
    parser.add_argument("-p", "--port", default=None,
                        help="????? (? COM3)")

    args = parser.parse_args()

    # ????WiFi??
    use_wifi = args.wifi or not args.serial

    if use_wifi:
        ip = args.ip or resolve_mdns() or DEFAULT_WIFI_IP
        cmd = args.command.lower()

        if cmd == "detect":
            s = http_get_status(ip)
            if s:
                print(f"  ESP32 ??? ({ip})")
                print(f"  ??: {s.get('mode','?')}  ??: {s.get('brightness','?')}")
            else:
                print(f"  [WARN] ????ESP32 ({ip})")
                print(f"  ???:")
                print(f"  1. ??? codex_led_wifi.ino ??")
                print(f"  2. ?????WiFi?? 'Codex-LED' (??: 12345678)")
                print(f"  3. ??????WiFi, ? --ip ??ESP32?IP??")

        elif cmd == "interactive":
            http_interactive(ip)

        elif cmd == "demo":
            demo_wifi(ip)

        elif cmd == "watch":
            watch_http(ip, args.arg or "codex_status.txt")

        elif cmd in ("idle","listen","think","work","write","done","error","off"):
            http_command(ip, cmd)

        elif cmd == "bright":
            http_command(ip, f"bright?val={args.arg or '128'}")

        else:
            print(f"  ????: {cmd}")
            print("  ??: idle, listen, think, work, write, done, error, off, interactive, demo, detect, watch")

    else:
        # USB ????
        port = args.port or find_esp32_port()
        if port is None:
            print("[ERROR] ????ESP32!")
            sys.exit(1)
        print(f"  ??: {port}")
        cmd = args.command.lower()

        if cmd == "detect":
            print(f"  ???ESP32: {port}")
        elif cmd == "interactive":
            serial_interactive(port)
        elif cmd == "demo":
            serial_demo(port)
        elif cmd in ("idle","listen","think","work","write","done","error","off"):
            send_serial(port, cmd.upper())
        elif cmd == "bright":
            send_serial(port, f"BRIGHT:{args.arg or '128'}")
        else:
            print(f"  ????: {cmd}")

if __name__ == "__main__":
    main()
