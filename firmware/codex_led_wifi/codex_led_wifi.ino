
/*
 * Codex LED Status Indicator - ESP32-C3 Firmware (WiFi + Serial) v2.0
 *
 * ??????WiFi?STA??????????????AP???
 * STA??????ESP32?????????????
 *
 * ??????? STA_SSID ? STA_PASS ???WiFi
 *
 * HTTP API:
 *   GET /idle     GET /listen   GET /think
 *   GET /work     GET /write    GET /done
 *   GET /error    GET /off      GET /bright?val=128
 *   GET /status   ??????JSON
 */

#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <Adafruit_NeoPixel.h>

// ===== ???? =====
#define DATA_PIN      3
#define NUM_LEDS      24
#define BUTTON_PIN    9

// ===== WiFi?? =====
// ??? ?????WiFi???? ???
const char* STA_SSID = "YOUR_WIFI_SSID";
const char* STA_PASS = "YOUR_WIFI_PASSWORD";

// AP??????STA????????
const char* AP_SSID = "Codex-LED";
const char* AP_PASS = "12345678";

WebServer server(80);
Adafruit_NeoPixel strip(NUM_LEDS, DATA_PIN, NEO_GRB + NEO_KHZ800);

enum CodexMode {
  MODE_IDLE, MODE_LISTEN, MODE_THINK, MODE_WORK,
  MODE_WRITE, MODE_DONE, MODE_ERROR, MODE_OFF
};
const char* MODE_NAMES[] = {"IDLE","LISTEN","THINK","WORK","WRITE","DONE","ERROR","OFF"};

CodexMode currentMode = MODE_IDLE;
uint8_t brightness = 80;
unsigned long modeStartTime = 0;
unsigned long lastCommandTime = 0;
bool wifiConnected = false;

// ????
float breathPhase = 0.0;
int chasePos = 0;       unsigned long lastChase = 0;
int scanPos = 0;        int scanDir = 1;  unsigned long lastScan = 0;
int writePos = 0;       unsigned long lastWrite = 0;
float writeFade[NUM_LEDS] = {0};
bool flashOn = false;   unsigned long lastFlash = 0;
uint8_t rainbowHue = 0; unsigned long lastRainbow = 0;
unsigned long lastDebounce = 0;
bool lastButton = true;

void setup() {
  Serial.begin(115200);
  delay(100);
  Serial.println("\n=== Codex LED WiFi v2.0 ===");

  pinMode(BUTTON_PIN, INPUT_PULLUP);
  strip.begin();
  strip.setBrightness(brightness);
  strip.clear();
  strip.show();

  setupWiFi();
  setupRoutes();
  server.begin();

  Serial.println("==============================");
  Serial.println("HTTP API ready:");
  Serial.println("  GET /idle /listen /think /work /write /done /error /off /status");
  Serial.println();

  modeStartTime = lastCommandTime = millis();
}

void setupWiFi() {
  WiFi.mode(WIFI_AP_STA);  // ??????WiFi?????

  // ??????WiFi
  if (strlen(STA_SSID) > 0 && strcmp(STA_SSID, "??WiFi?") != 0) {
    Serial.print("Connecting to WiFi: ");
    Serial.print(STA_SSID);

    WiFi.begin(STA_SSID, STA_PASS);
    int tries = 0;
    while (WiFi.status() != WL_CONNECTED && tries < 30) {
      delay(500);
      Serial.print(".");
      tries++;
    }

    if (WiFi.status() == WL_CONNECTED) {
      wifiConnected = true;
      Serial.println("\nWiFi connected!");
      Serial.print("IP address: ");
      Serial.println(WiFi.localIP());
      Serial.println("(Your PC is still online - same network!)");

  // Start mDNS so we can use codex-led.local
  if (MDNS.begin("codex-led")) {
    Serial.println("mDNS: codex-led.local");
  }

      // ????????AP?????????
      // WiFi.softAPdisconnect(true);
      return;
    }
    Serial.println("\nWiFi connect failed, starting AP mode...");
  }

  // ?????AP??
  WiFi.softAP(AP_SSID, AP_PASS);
  Serial.println("AP mode: Codex-LED (password: 12345678)");
  Serial.print("AP IP: ");
  Serial.println(WiFi.softAPIP());
  Serial.println("WARNING: Your PC will lose internet when connected to this AP!");
}

void setupRoutes() {
  server.on("/", []() {
    String html = "<html><head><meta charset='utf-8'><meta name='viewport' content='width=device-width,initial-scale=1'>";
    html += "<title>Codex LED</title>";
    html += "<style>body{font-family:Arial;background:#1a1a2e;color:#eee;text-align:center;padding:15px;margin:0}";
    html += "h1{color:#e94560;font-size:1.6em;margin:10px 0}";
    html += ".mode{display:inline-block;margin:4px;padding:12px 16px;background:#16213e;color:#eee;";
    html += "border-radius:8px;text-decoration:none;font-weight:bold;font-size:0.9em;min-width:60px}";
    html += ".mode:hover{background:#e94560;color:#fff}.current{color:#0f0;margin:10px 0}";
    html += ".slider{width:80%;max-width:300px;margin:10px 0}";
    html += "p{margin:5px 0}</style></head><body>";
    html += "<h1>&#x1f4a1; Codex LED</h1>";
    html += "<p class='current'>Current: <b>" + String(MODE_NAMES[currentMode]) + "</b></p>";
    for (int i = 0; i < 8; i++) {
      html += "<a class='mode' href='/" + String(MODE_NAMES[i]) + "'>" + String(MODE_NAMES[i]) + "</a>";
    }
    html += "<br><br>";
    html += "<a class='mode' href='/bright?val=30'>&#x1f505;</a>";
    html += "<a class='mode' href='/bright?val=100'>&#x1f4a1;</a>";
    html += "<a class='mode' href='/bright?val=200'>&#x1f4a1;</a>";
    html += "</body></html>";
    server.send(200, "text/html;charset=utf-8", html);
  });

  server.on("/idle",    [](){ setMode(MODE_IDLE);   server.send(200,"text/plain","OK IDLE"); });
  server.on("/listen",  [](){ setMode(MODE_LISTEN); server.send(200,"text/plain","OK LISTEN"); });
  server.on("/think",   [](){ setMode(MODE_THINK);  server.send(200,"text/plain","OK THINK"); });
  server.on("/work",    [](){ setMode(MODE_WORK);   server.send(200,"text/plain","OK WORK"); });
  server.on("/write",   [](){ setMode(MODE_WRITE);  server.send(200,"text/plain","OK WRITE"); });
  server.on("/done",    [](){ setMode(MODE_DONE);   server.send(200,"text/plain","OK DONE"); });
  server.on("/error",   [](){ setMode(MODE_ERROR);  server.send(200,"text/plain","OK ERROR"); });
  server.on("/off",     [](){ setMode(MODE_OFF);    server.send(200,"text/plain","OK OFF"); });

  server.on("/bright",  []() {
    if (server.hasArg("val")) {
      int v = server.arg("val").toInt();
      if (v >= 0 && v <= 255) { brightness = v; strip.setBrightness(brightness); }
    }
    server.send(200,"text/plain","BRIGHT="+String(brightness));
  });

  server.on("/status",  []() {
    String json = "{\"mode\":\""+String(MODE_NAMES[currentMode])+"\",\"brightness\":"+String(brightness);
    json += ",\"wifi\":\"" + String(wifiConnected ? "STA" : "AP") + "\"";
    json += ",\"ip\":\"" + (wifiConnected ? WiFi.localIP().toString() : WiFi.softAPIP().toString()) + "\"}";
    server.send(200,"application/json",json);
  });
}

void loop() {
  server.handleClient();
  handleSerial();
  handleButton();

  if (currentMode != MODE_IDLE && currentMode != MODE_OFF) {
    if (millis() - lastCommandTime > 60000) {
      if (currentMode == MODE_DONE && millis() - modeStartTime < 5000) return;
      setMode(MODE_IDLE);
    }
  }
  renderMode();
}

void handleSerial() {
  static String buf = "";
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n' || c == '\r') {
      if (buf.length() > 0) {
        buf.trim(); buf.toUpperCase();
        if (buf=="IDLE") setMode(MODE_IDLE);
        else if (buf=="LISTEN") setMode(MODE_LISTEN);
        else if (buf=="THINK") setMode(MODE_THINK);
        else if (buf=="WORK") setMode(MODE_WORK);
        else if (buf=="WRITE") setMode(MODE_WRITE);
        else if (buf=="DONE") setMode(MODE_DONE);
        else if (buf=="ERROR") setMode(MODE_ERROR);
        else if (buf=="OFF") setMode(MODE_OFF);
        else if (buf.startsWith("BRIGHT:")) {
          int v = buf.substring(7).toInt();
          if (v>=0&&v<=255){brightness=v;strip.setBrightness(brightness);}
        }
        Serial.println("OK");
        buf = "";
      }
    } else buf += c;
  }
}

void handleButton() {
  int r = digitalRead(BUTTON_PIN);
  if (r != lastButton) lastDebounce = millis();
  if (millis()-lastDebounce>50 && r==LOW && lastButton==true)
    setMode((CodexMode)((currentMode+1)%8));
  lastButton = r;
}

void setMode(CodexMode m) {
  if (currentMode != m) {
    currentMode = m;
    modeStartTime = lastCommandTime = millis();
    chasePos=scanPos=writePos=0;scanDir=1;
    flashOn=false;rainbowHue=0;breathPhase=0;
    memset(writeFade,0,sizeof(writeFade));
    strip.clear();
  }
}

void renderMode() {
  switch(currentMode) {
    case MODE_IDLE:   animIdle(); break;
    case MODE_LISTEN: animListen(); break;
    case MODE_THINK:  animThink(); break;
    case MODE_WORK:   animWork(); break;
    case MODE_WRITE:  animWrite(); break;
    case MODE_DONE:   animDone(); break;
    case MODE_ERROR:  animError(); break;
    case MODE_OFF:    animOff(); break;
  }
}

// ===== ???? =====

void animIdle() {
  breathPhase += 0.02;
  if (breathPhase > TWO_PI) breathPhase -= TWO_PI;
  uint8_t b = (uint8_t)((sin(breathPhase) * 0.5 + 0.5) * brightness * 0.6);
  fillAll(strip.Color(0, 0, b));
  strip.show(); delay(15);
}

void animListen() {
  breathPhase += 0.03;
  if (breathPhase > TWO_PI) breathPhase -= TWO_PI;
  uint8_t v = (uint8_t)((sin(breathPhase) * 0.4 + 0.6) * brightness * 0.5);
  fillAll(strip.Color(v, v, v));
  strip.show(); delay(15);
}

void animThink() {
  if (millis() - lastChase >= 40) {
    lastChase = millis(); strip.clear();
    for (int i = 0; i < NUM_LEDS; i++) {
      int dist = (i - chasePos + NUM_LEDS) % NUM_LEDS;
      if (dist < 8) {
        float fade = 1.0 - dist / 8.0;
        strip.setPixelColor(i,
          (uint8_t)(255 * fade * brightness / 255.0),
          (uint8_t)(180 * fade * brightness / 255.0), 0);
      }
    }
    strip.show(); chasePos = (chasePos + 1) % NUM_LEDS;
  }
}

void animWork() {
  if (millis() - lastScan >= 30) {
    lastScan = millis(); strip.clear();
    for (int i = 0; i < NUM_LEDS; i++) {
      int dist = abs(i - scanPos);
      if (dist < 3)
        strip.setPixelColor(i, 0, (uint8_t)(255*(1.0-dist/3.0)*brightness/255.0), 0);
    }
    int s = scanDir > 0 ? 0 : scanPos+1, e = scanDir > 0 ? scanPos : NUM_LEDS;
    for (int i = s; i < e; i++)
      strip.setPixelColor(i, 0, (uint8_t)(40*brightness/255.0), 0);
    strip.show();
    scanPos += scanDir;
    if (scanPos >= NUM_LEDS) { scanPos = NUM_LEDS-1; scanDir = -1; }
    if (scanPos < 0) { scanPos = 0; scanDir = 1; }
  }
}

void animWrite() {
  if (millis() - lastWrite >= 60) {
    lastWrite = millis();
    for(int i=0;i<NUM_LEDS;i++){writeFade[i]*=0.92;if(writeFade[i]<0.01)writeFade[i]=0;}
    writeFade[writePos]=1.0; writePos=(writePos+1)%NUM_LEDS;
    for(int i=0;i<NUM_LEDS;i++){
      if(writeFade[i]>0)
        strip.setPixelColor(i,(uint8_t)(180*writeFade[i]*brightness/255.0),0,(uint8_t)(255*writeFade[i]*brightness/255.0));
      else strip.setPixelColor(i,0);
    }
    strip.show();
  }
}

void animDone() {
  if (millis() - lastRainbow >= 25) {
    lastRainbow = millis();
    for (int i = 0; i < NUM_LEDS; i++) {
      uint32_t c = wheel((rainbowHue + i*8)%256);
      strip.setPixelColor(i,
        (uint8_t)(((c>>16)&0xFF)*brightness/255),
        (uint8_t)(((c>>8)&0xFF)*brightness/255),
        (uint8_t)((c&0xFF)*brightness/255));
    }
    strip.show(); rainbowHue++;
  }
}

void animError() {
  if (millis() - lastFlash >= 150) {
    lastFlash = millis(); flashOn = !flashOn;
    fillAll(flashOn?strip.Color(brightness,0,0):strip.Color(20,0,0));
    strip.show();
  }
}

void animOff() { fillAll(strip.Color(0,0,0)); strip.show(); }

void fillAll(uint32_t c) { for(int i=0;i<NUM_LEDS;i++) strip.setPixelColor(i,c); }

uint32_t wheel(byte pos) {
  pos=255-pos;
  if(pos<85)return strip.Color(255-pos*3,0,pos*3);
  if(pos<170){pos-=85;return strip.Color(0,pos*3,255-pos*3);}
  pos-=170;return strip.Color(pos*3,255-pos*3,0);
}
