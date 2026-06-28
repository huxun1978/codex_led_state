/*
 * Codex LED Status Indicator - ESP32-C3 Firmware
 * ??USB????????24?WS2812?????Codex????
 *
 * ???? (115200 baud):
 *   IDLE    - ???? (??)
 *   LISTEN  - ???? (????)
 *   THINK   - ?????? (????)
 *   WORK    - ???? (????)
 *   WRITE   - ???? (???)
 *   DONE    - ???? (????, 5?????IDLE)
 *   ERROR   - ???? (??)
 *   OFF     - ?????
 *   BRIGHT:N - ???? (0-255)
 *
 * ????:
 *   DATA_PIN = 3 (WS2812???)
 *   ???? = 24
 *   BOOT?? = 9 (?????)
 */

#include <Adafruit_NeoPixel.h>

#define DATA_PIN      3
#define NUM_LEDS      24
#define BUTTON_PIN    9

#define BREATH_SPEED   8
#define CHASE_SPEED    40
#define SCAN_SPEED     30
#define FLASH_SPEED    150
#define CELEBRATE_TIME 5000
#define COMMAND_TIMEOUT 60000

Adafruit_NeoPixel strip(NUM_LEDS, DATA_PIN, NEO_GRB + NEO_KHZ800);

enum CodexMode {
  MODE_IDLE,
  MODE_LISTEN,
  MODE_THINK,
  MODE_WORK,
  MODE_WRITE,
  MODE_DONE,
  MODE_ERROR,
  MODE_OFF
};

CodexMode currentMode = MODE_IDLE;
CodexMode previousMode = MODE_IDLE;
unsigned long modeStartTime = 0;
unsigned long lastCommandTime = 0;
uint8_t brightness = 80;

float breathPhase = 0.0;
int chasePos = 0;
unsigned long lastChaseTime = 0;
int scanPos = 0;
int scanDir = 1;
unsigned long lastScanTime = 0;
int writePos = 0;
unsigned long lastWriteTime = 0;
float writeFade[NUM_LEDS] = {0};
bool flashOn = false;
unsigned long lastFlashTime = 0;
uint8_t rainbowHue = 0;
unsigned long lastRainbowTime = 0;

unsigned long lastDebounceTime = 0;
bool lastButtonState = true;
String serialBuffer = "";

void setup() {
  Serial.begin(115200);
  delay(100);
  Serial.println("\n=== Codex LED Status Indicator ===");
  Serial.println("ESP32-C3 + WS2812 x24");
  Serial.println("Commands: IDLE LISTEN THINK WORK WRITE DONE ERROR OFF");
  Serial.println("==================================\n");

  pinMode(BUTTON_PIN, INPUT_PULLUP);

  strip.begin();
  strip.setBrightness(brightness);
  strip.clear();
  strip.show();

  modeStartTime = millis();
  lastCommandTime = millis();
}

void loop() {
  handleSerial();
  handleButton();

  if (currentMode != MODE_IDLE && currentMode != MODE_OFF) {
    if (millis() - lastCommandTime > COMMAND_TIMEOUT) {
      if (currentMode == MODE_DONE) {
        if (millis() - modeStartTime > CELEBRATE_TIME) {
          setMode(MODE_IDLE);
        }
      } else {
        setMode(MODE_IDLE);
      }
    }
  }

  renderMode();
}

void handleSerial() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n' || c == '\r') {
      if (serialBuffer.length() > 0) {
        processCommand(serialBuffer);
        serialBuffer = "";
      }
    } else {
      serialBuffer += c;
    }
  }
}

void processCommand(String cmd) {
  cmd.trim();
  cmd.toUpperCase();

  if (cmd == "IDLE")       { setMode(MODE_IDLE);   Serial.println("OK: IDLE"); }
  else if (cmd == "LISTEN") { setMode(MODE_LISTEN); Serial.println("OK: LISTEN"); }
  else if (cmd == "THINK")  { setMode(MODE_THINK);  Serial.println("OK: THINK"); }
  else if (cmd == "WORK")   { setMode(MODE_WORK);   Serial.println("OK: WORK"); }
  else if (cmd == "WRITE")  { setMode(MODE_WRITE);  Serial.println("OK: WRITE"); }
  else if (cmd == "DONE")   { setMode(MODE_DONE);   Serial.println("OK: DONE"); }
  else if (cmd == "ERROR")  { setMode(MODE_ERROR);  Serial.println("OK: ERROR"); }
  else if (cmd == "OFF")    { setMode(MODE_OFF);    Serial.println("OK: OFF"); }
  else if (cmd.startsWith("BRIGHT:")) {
    int val = cmd.substring(7).toInt();
    if (val >= 0 && val <= 255) {
      brightness = val;
      strip.setBrightness(brightness);
      Serial.print("OK: BRIGHT=");
      Serial.println(brightness);
    }
  }
  else { Serial.print("ERR: Unknown '"); Serial.print(cmd); Serial.println("'"); }
}

void setMode(CodexMode mode) {
  if (currentMode != mode) {
    previousMode = currentMode;
    currentMode = mode;
    modeStartTime = millis();
    lastCommandTime = millis();
    chasePos = 0; scanPos = 0; scanDir = 1;
    writePos = 0; flashOn = false; rainbowHue = 0; breathPhase = 0.0;
    memset(writeFade, 0, sizeof(writeFade));
    strip.clear();
  }
}

void handleButton() {
  int reading = digitalRead(BUTTON_PIN);
  if (reading != lastButtonState) lastDebounceTime = millis();
  if ((millis() - lastDebounceTime) > 50) {
    if (reading == LOW && lastButtonState == true) {
      int next = (currentMode + 1) % 8;
      setMode((CodexMode)next);
      Serial.print("BTN: mode=");
      Serial.println(next);
    }
  }
  lastButtonState = reading;
}

void renderMode() {
  switch (currentMode) {
    case MODE_IDLE:   animIdle();   break;
    case MODE_LISTEN: animListen(); break;
    case MODE_THINK:  animThink();  break;
    case MODE_WORK:   animWork();   break;
    case MODE_WRITE:  animWrite();  break;
    case MODE_DONE:   animDone();   break;
    case MODE_ERROR:  animError();  break;
    case MODE_OFF:    animOff();    break;
  }
}

// ---- IDLE: ???? ----
void animIdle() {
  breathPhase += 0.02;
  if (breathPhase > TWO_PI) breathPhase -= TWO_PI;
  uint8_t b = (uint8_t)((sin(breathPhase) * 0.5 + 0.5) * brightness * 0.6);
  fillAll(strip.Color(0, 0, b));
  strip.show();
  delay(15);
}

// ---- LISTEN: ???? ----
void animListen() {
  breathPhase += 0.03;
  if (breathPhase > TWO_PI) breathPhase -= TWO_PI;
  uint8_t v = (uint8_t)((sin(breathPhase) * 0.4 + 0.6) * brightness * 0.5);
  fillAll(strip.Color(v, v, v));
  strip.show();
  delay(15);
}

// ---- THINK: ?????? ----
void animThink() {
  unsigned long now = millis();
  if (now - lastChaseTime >= CHASE_SPEED) {
    lastChaseTime = now;
    strip.clear();
    for (int i = 0; i < NUM_LEDS; i++) {
      int dist = (i - chasePos + NUM_LEDS) % NUM_LEDS;
      if (dist < 8) {
        float fade = 1.0 - (float)dist / 8.0;
        uint8_t r = (uint8_t)(255 * fade * brightness / 255.0);
        uint8_t g = (uint8_t)(180 * fade * brightness / 255.0);
        strip.setPixelColor(i, r, g, 0);
      }
    }
    strip.show();
    chasePos = (chasePos + 1) % NUM_LEDS;
  }
}

// ---- WORK: ???? ----
void animWork() {
  unsigned long now = millis();
  if (now - lastScanTime >= SCAN_SPEED) {
    lastScanTime = now;
    strip.clear();
    for (int i = 0; i < NUM_LEDS; i++) {
      int dist = abs(i - scanPos);
      if (dist < 3) {
        float fade = 1.0 - (float)dist / 3.0;
        uint8_t g = (uint8_t)(255 * fade * brightness / 255.0);
        strip.setPixelColor(i, 0, g, 0);
      }
    }
    if (scanDir > 0) {
      for (int i = 0; i < scanPos; i++) {
        uint8_t g = (uint8_t)(40 * brightness / 255.0);
        strip.setPixelColor(i, 0, g, 0);
      }
    } else {
      for (int i = scanPos + 1; i < NUM_LEDS; i++) {
        uint8_t g = (uint8_t)(40 * brightness / 255.0);
        strip.setPixelColor(i, 0, g, 0);
      }
    }
    strip.show();
    scanPos += scanDir;
    if (scanPos >= NUM_LEDS) { scanPos = NUM_LEDS - 1; scanDir = -1; }
    if (scanPos < 0) { scanPos = 0; scanDir = 1; }
  }
}

// ---- WRITE: ?????? ----
void animWrite() {
  unsigned long now = millis();
  if (now - lastWriteTime >= 60) {
    lastWriteTime = now;
    for (int i = 0; i < NUM_LEDS; i++) {
      writeFade[i] *= 0.92;
      if (writeFade[i] < 0.01) writeFade[i] = 0;
    }
    writeFade[writePos] = 1.0;
    writePos = (writePos + 1) % NUM_LEDS;
    for (int i = 0; i < NUM_LEDS; i++) {
      if (writeFade[i] > 0) {
        uint8_t r = (uint8_t)(180 * writeFade[i] * brightness / 255.0);
        uint8_t b = (uint8_t)(255 * writeFade[i] * brightness / 255.0);
        strip.setPixelColor(i, r, 0, b);
      } else {
        strip.setPixelColor(i, 0, 0, 0);
      }
    }
    strip.show();
  }
}

// ---- DONE: ???? ----
void animDone() {
  unsigned long now = millis();
  if (now - lastRainbowTime >= 25) {
    lastRainbowTime = now;
    for (int i = 0; i < NUM_LEDS; i++) {
      uint8_t hue = (rainbowHue + i * 8) % 256;
      uint32_t color = wheel(hue);
      strip.setPixelColor(i, dimColor(color, brightness));
    }
    strip.show();
    rainbowHue++;
  }
}

// ---- ERROR: ???? ----
void animError() {
  unsigned long now = millis();
  if (now - lastFlashTime >= FLASH_SPEED) {
    lastFlashTime = now;
    flashOn = !flashOn;
    fillAll(flashOn ? strip.Color(brightness, 0, 0) : strip.Color(20, 0, 0));
    strip.show();
  }
}

// ---- OFF: ?? ----
void animOff() {
  fillAll(strip.Color(0, 0, 0));
  strip.show();
}

void fillAll(uint32_t color) {
  for (int i = 0; i < NUM_LEDS; i++) strip.setPixelColor(i, color);
}

uint32_t wheel(byte pos) {
  pos = 255 - pos;
  if (pos < 85)  return strip.Color(255 - pos * 3, 0, pos * 3);
  if (pos < 170) { pos -= 85; return strip.Color(0, pos * 3, 255 - pos * 3); }
  pos -= 170;
  return strip.Color(pos * 3, 255 - pos * 3, 0);
}

uint32_t dimColor(uint32_t color, uint8_t scale) {
  uint8_t r = ((color >> 16) & 0xFF) * scale / 255;
  uint8_t g = ((color >> 8) & 0xFF) * scale / 255;
  uint8_t b = (color & 0xFF) * scale / 255;
  return strip.Color(r, g, b);
}
