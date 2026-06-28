
#!/usr/bin/env python3
"""Codex Daemon v4 - Simple, reliable state machine. No skill needed."""
import psutil, time, os
from datetime import datetime

STATUS = r"C:\Users\huawei\Documents\Ledlight\status.txt"

class Monitor:
    def __init__(self):
        self.state = "IDLE"
        self.pid = None
        self.children = set()
        self.active_since = 0
        
    def write(self, s):
        if s != self.state:
            self.state = s
            with open(STATUS, 'w', encoding='utf-8') as f:
                f.write(s)
            print(f"  [{datetime.now():%H:%M:%S}] {s}")

    def find(self):
        for p in psutil.process_iter(['pid', 'exe']):
            try:
                exe = (p.info['exe'] or '').lower()
                if 'hermes-agent' not in exe:
                    continue
                cmd = p.cmdline()
                # Agent process: runs "python -" (reads script from stdin)
                # Daemon/watch have script filenames - skip them
                if len(cmd) <= 2 and cmd[-1] == '-':
                    return p.pid
            except: pass
        return None

    def get_children(self):
        if not self.pid: return set()
        try: return {c.pid for c in psutil.Process(self.pid).children(recursive=True)}
        except: return set()

    def run(self):
        print("  Codex Daemon v4 - Autonomous\n")
        while True:
            try:
                if not self.pid:
                    self.pid = self.find()
                    if not self.pid: time.sleep(2); continue

                children = self.get_children()
                new = children - self.children
                lost = self.children - children
                self.children = children
                now = time.time()

                if new and self.state == "IDLE":
                    # Activity started - brief THINK then WORK
                    self.write("THINK")
                    time.sleep(0.8)
                    self.write("WORK")
                    self.active_since = now

                elif children and self.state == "THINK":
                    # Already showing THINK, switch to WORK
                    if now - self.active_since > 0.8:
                        self.write("WORK")
                    self.active_since = now

                elif children and self.state == "IDLE":
                    # Missed the transition, go straight to WORK
                    self.write("WORK")
                    self.active_since = now

                elif children and self.state in ("WORK", "WRITE"):
                    self.active_since = now  # Still working

                elif not children and self.state in ("WORK", "WRITE"):
                    # Just finished
                    if now - self.active_since > 1:
                        self.write("DONE")
                        time.sleep(2)
                        self.write("IDLE")

                elif not children and self.state == "THINK":
                    # Brief THINK but no actual work - back to IDLE
                    if now - self.active_since > 3:
                        self.write("IDLE")

                time.sleep(0.8)

            except KeyboardInterrupt:
                print("\n  Stopped"); self.write("IDLE"); break
            except Exception as e:
                print(f"  err: {e}"); time.sleep(2)

Monitor().run()
