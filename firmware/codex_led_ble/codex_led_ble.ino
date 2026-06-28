
/*
 * Codex LED - Bluetooth Serial Edition (ESP32-C3)
 * Uses Bluetooth Classic SPP (Serial Port Profile)
 * Shows up as a COM port on Windows - no BLE scanning needed!
 *
 * Hardware: 24x WS2812 on GPIO3
 * Pairing: Search for "Codex-LED" in Windows Bluetooth settings
 */

#include <BluetoothSerial.h>
#include <Adafruit_NeoPixel.h>

#define DATA_PIN      3
#define NUM_LEDS      24

BluetoothSerial SerialBT;
Adafruit_NeoPixel strip(NUM_LEDS, DATA_PIN, NEO_GRB + NEO_KHZ800);

enum CodexMode {
  MODE_IDLE, MODE_LISTEN, MODE_THINK, MODE_WORK,
  MODE_WRITE, MODE_DONE, MODE_ERROR, MODE_OFF
};
const char* MODE_NAMES[] = {"IDLE","LISTEN","THINK","WORK","WRITE","DONE","ERROR","OFF"};

CodexMode currentMode = MODE_IDLE;
uint8_t brightness = 80;
unsigned long modeStartTime = 0, lastCommandTime = 0;

// Animation
float breathPhase = 0.0;
int chasePos = 0;       unsigned long lastChase = 0;
int scanPos = 0;        int scanDir = 1;  unsigned long lastScan = 0;
int writePos = 0;       unsigned long lastWrite = 0;
float writeFade[NUM_LEDS] = {0};
bool flashOn = false;   unsigned long lastFlash = 0;
uint8_t rainbowHue = 0; unsigned long lastRainbow = 0;

String btBuffer = "";

void setMode(CodexMode m) {
  if (currentMode != m) {
    currentMode = m;
    modeStartTime = lastCommandTime = millis();
    chasePos=scanPos=writePos=0; scanDir=1;
    flashOn=false; rainbowHue=0; breathPhase=0;
    memset(writeFade,0,sizeof(writeFade));
    strip.clear();
    SerialBT.print("OK ");
    SerialBT.println(MODE_NAMES[m]);
  }
}

void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println("=== Codex LED BT ===");

  strip.begin();
  strip.setBrightness(brightness);
  strip.clear();
  strip.show();

  // Start Bluetooth Serial
  if (SerialBT.begin("Codex-LED")) {
    Serial.println("Bluetooth ready! Pair with 'Codex-LED'");
  } else {
    Serial.println("Bluetooth init failed!");
  }

  modeStartTime = lastCommandTime = millis();
}

void loop() {
  // Handle Bluetooth commands
  while (SerialBT.available()) {
    char c = SerialBT.read();
    if (c == '\n' || c == '\r') {
      if (btBuffer.length() > 0) {
        btBuffer.trim();
        btBuffer.toUpperCase();

        if (btBuffer == "IDLE")       setMode(MODE_IDLE);
        else if (btBuffer == "LISTEN") setMode(MODE_LISTEN);
        else if (btBuffer == "THINK")  setMode(MODE_THINK);
        else if (btBuffer == "WORK")   setMode(MODE_WORK);
        else if (btBuffer == "WRITE")  setMode(MODE_WRITE);
        else if (btBuffer == "DONE")   setMode(MODE_DONE);
        else if (btBuffer == "ERROR")  setMode(MODE_ERROR);
        else if (btBuffer == "OFF")    setMode(MODE_OFF);
        else if (btBuffer.startsWith("B:")) {
          int v = btBuffer.substring(2).toInt();
          if (v>=0 && v<=255) { brightness=v; strip.setBrightness(brightness); }
        }
        btBuffer = "";
      }
    } else {
      btBuffer += c;
    }
  }

  // Auto-return to IDLE
  if (currentMode != MODE_IDLE && currentMode != MODE_OFF) {
    if (millis() - lastCommandTime > 60000) {
      if (currentMode == MODE_DONE && millis() - modeStartTime < 5000) return;
      setMode(MODE_IDLE);
    }
  }

  renderMode();
}

void renderMode() {
  switch(currentMode) {
    case MODE_IDLE: animIdle(); break;   case MODE_LISTEN: animListen(); break;
    case MODE_THINK: animThink(); break; case MODE_WORK: animWork(); break;
    case MODE_WRITE: animWrite(); break; case MODE_DONE: animDone(); break;
    case MODE_ERROR: animError(); break; case MODE_OFF: animOff(); break;
  }
}

// === Animation functions ===
void animIdle() {
  breathPhase+=0.02; if(breathPhase>TWO_PI)breathPhase-=TWO_PI;
  uint8_t b=(uint8_t)((sin(breathPhase)*0.5+0.5)*brightness*0.6);
  fillAll(strip.Color(0,0,b)); strip.show(); delay(15);
}
void animListen() {
  breathPhase+=0.03; if(breathPhase>TWO_PI)breathPhase-=TWO_PI;
  uint8_t v=(uint8_t)((sin(breathPhase)*0.4+0.6)*brightness*0.5);
  fillAll(strip.Color(v,v,v)); strip.show(); delay(15);
}
void animThink() {
  if(millis()-lastChase>=40){lastChase=millis();strip.clear();
    for(int i=0;i<NUM_LEDS;i++){int dist=(i-chasePos+NUM_LEDS)%NUM_LEDS;
      if(dist<8){float f=1.0-dist/8.0;strip.setPixelColor(i,(uint8_t)(255*f*brightness/255),(uint8_t)(180*f*brightness/255),0);}}
    strip.show();chasePos=(chasePos+1)%NUM_LEDS;}
}
void animWork() {
  if(millis()-lastScan>=30){lastScan=millis();strip.clear();
    for(int i=0;i<NUM_LEDS;i++){int dist=abs(i-scanPos);
      if(dist<3)strip.setPixelColor(i,0,(uint8_t)(255*(1.0-dist/3.0)*brightness/255),0);}
    int s=scanDir>0?0:scanPos+1,e=scanDir>0?scanPos:NUM_LEDS;
    for(int i=s;i<e;i++)strip.setPixelColor(i,0,(uint8_t)(40*brightness/255),0);
    strip.show();scanPos+=scanDir;
    if(scanPos>=NUM_LEDS){scanPos=NUM_LEDS-1;scanDir=-1;}if(scanPos<0){scanPos=0;scanDir=1;}
  }
}
void animWrite() {
  if(millis()-lastWrite>=60){lastWrite=millis();
    for(int i=0;i<NUM_LEDS;i++){writeFade[i]*=0.92;if(writeFade[i]<0.01)writeFade[i]=0;}
    writeFade[writePos]=1.0;writePos=(writePos+1)%NUM_LEDS;
    for(int i=0;i<NUM_LEDS;i++){if(writeFade[i]>0)strip.setPixelColor(i,(uint8_t)(180*writeFade[i]*brightness/255),0,(uint8_t)(255*writeFade[i]*brightness/255));else strip.setPixelColor(i,0);}
    strip.show();
  }
}
void animDone() {
  if(millis()-lastRainbow>=25){lastRainbow=millis();
    for(int i=0;i<NUM_LEDS;i++){uint32_t c=wheel((rainbowHue+i*8)%256);
      strip.setPixelColor(i,((c>>16)&0xFF)*brightness/255,((c>>8)&0xFF)*brightness/255,(c&0xFF)*brightness/255);}
    strip.show();rainbowHue++;
  }
}
void animError() {
  if(millis()-lastFlash>=150){lastFlash=millis();flashOn=!flashOn;
    fillAll(flashOn?strip.Color(brightness,0,0):strip.Color(20,0,0));strip.show();}
}
void animOff(){fillAll(strip.Color(0,0,0));strip.show();}

void fillAll(uint32_t c){for(int i=0;i<NUM_LEDS;i++)strip.setPixelColor(i,c);}

uint32_t wheel(byte pos){
  pos=255-pos;if(pos<85)return strip.Color(255-pos*3,0,pos*3);
  if(pos<170){pos-=85;return strip.Color(0,pos*3,255-pos*3);}
  pos-=170;return strip.Color(pos*3,255-pos*3,0);
}
