
#!/usr/bin/env python3
"""
Codex State Monitor v2 - Detects state by monitoring text growth in Codex UI
Uses Chrome DevTools Protocol (port 9229) to read thread text in real time.

How it works:
- Text growing = THINK (Codex generating response)
- Text stopped growing = DONE or IDLE
- Text contains "running command" indicators = WORK (temporarily use manual triggers)
"""

import asyncio, json, websockets, urllib.request, time, sys
from datetime import datetime

STATUS_FILE = r"C:\Users\huawei\Documents\Ledlight\status.txt"
CDP_URL = "http://127.0.0.1:9229/json"
POLL_INTERVAL = 0.6  # seconds

class CodexMonitor:
    def __init__(self):
        self.state = "IDLE"
        self.ws_url = None
        self.last_len = 0
        self.last_change_time = 0
        self.growth_streak = 0
        self.stable_streak = 0
        self.done_shown = False

    def write(self, s):
        if s != self.state:
            self.state = s
            with open(STATUS_FILE, 'w', encoding='utf-8') as f:
                f.write(s)
            print(f"  [{datetime.now():%H:%M:%S}] {s}")

    async def get_ws_url(self):
        try:
            resp = urllib.request.urlopen(CDP_URL, timeout=3)
            pages = json.loads(resp.read())
            if pages: return pages[0]['webSocketDebuggerUrl']
        except: pass
        return None

    async def get_thread_len(self, ws, msg_id):
        code = '(()=>{let t=document.querySelector("[data-app-action-timeline-scroll]");return t?t.innerText.length:0})()'
        await ws.send(json.dumps({
            'id': msg_id, 'method': 'Runtime.evaluate',
            'params': {'expression': code, 'returnByValue': True}
        }))
        while True:
            r = await asyncio.wait_for(ws.recv(), timeout=5)
            data = json.loads(r)
            if data.get('id') == msg_id:
                val = data.get('result',{}).get('result',{}).get('value',0)
                return int(val) if val else 0

    async def run(self):
        print("  Codex State Monitor v2")
        print("  Detecting state via text growth (CDP port 9229)")
        print(f"  Status: {STATUS_FILE}\n")

        msg_id = 100

        while True:
            try:
                if not self.ws_url:
                    self.ws_url = await self.get_ws_url()
                    if not self.ws_url:
                        await asyncio.sleep(2)
                        continue

                async with websockets.connect(self.ws_url, max_size=2**24) as ws:
                    await ws.send(json.dumps({'id':1,'method':'Runtime.enable'}))
                    await asyncio.wait_for(ws.recv(), timeout=5)

                    # Get initial length
                    msg_id += 1
                    self.last_len = await self.get_thread_len(ws, msg_id)
                    print(f"  Initial text length: {self.last_len}")

                    while True:
                        await asyncio.sleep(POLL_INTERVAL)
                        msg_id += 1
                        current_len = await self.get_thread_len(ws, msg_id)

                        delta = current_len - self.last_len
                        now = time.time()

                        if delta > 0:
                            # Text is growing -> THINK
                            self.growth_streak += 1
                            self.stable_streak = 0
                            self.done_shown = False
                            if self.growth_streak >= 1:
                                self.write("THINK")
                            self.last_change_time = now
                        elif self.state == "THINK":
                            # Text stabilized -> DONE -> IDLE
                            self.growth_streak = 0
                            self.stable_streak += 1
                            if self.stable_streak >= 4 and not self.done_shown:
                                self.write("DONE")
                                self.done_shown = True
                                await asyncio.sleep(2)
                                self.write("IDLE")

                        self.last_len = current_len

            except (websockets.ConnectionClosed, asyncio.TimeoutError, ConnectionRefusedError):
                self.ws_url = None
                await asyncio.sleep(2)
            except KeyboardInterrupt:
                print("\n  Stopped")
                self.write("IDLE")
                break
            except Exception as e:
                print(f"  Error: {e}")
                self.ws_url = None
                await asyncio.sleep(2)

if __name__ == "__main__":
    asyncio.run(CodexMonitor().run())
