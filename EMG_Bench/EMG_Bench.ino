// Regaining Control | Leonardo v0.3.0-test | protected ENV -> A0
// AI-assisted test sketch. Arduino Mouse library: https://docs.arduino.cc/libraries/mouse/
// Serial 9600. p = preview, m = live after preview, x = stop.
// ClickTest.html uses w instead of m and sends '.' while its target is active.
#include <Mouse.h>

// 17 Dec: settled rest 2-3, sustained effort 7-16 (10-bit ADC counts).
const int PRESS = 7, RELEASE = 4;
const byte HIGH_BLOCKS = 4, LOW_BLOCKS = 16;  // about 44 ms / 176 ms
const unsigned long MAX_RUN_MS = 60000;
enum Mode { OFF, PREVIEW, LIVE };
Mode mode = OFF;
bool connected = false, ready = false, tested = false, web = false;
byte highs = 0, lows = 0;
unsigned long startMs = 0, lastHit = 0, lastReport = 0, lastBeat = 0;

void resetState() {
  mode = OFF;
  ready = tested = web = false;
  highs = lows = 0;
  digitalWrite(LED_BUILTIN, LOW);
}

// Match the ten-sample averaging used during the A0 recording.
int readENV() {
  int sum = 0;
  for (byte i = 0; i < 10; i++) {
    int raw = analogRead(A0);
    if (raw >= 970) return -1;  // near full scale; software cannot protect A0
    sum += raw;
    delay(1);
  }
  return (sum + 5) / 10;
}

void setup() {
  pinMode(LED_BUILTIN, OUTPUT);
  resetState();
  Serial.begin(9600);
  Mouse.begin();
}

void loop() {
  if (!Serial.dtr()) {
    resetState();
    connected = false;
    delay(10);
    return;
  }
  if (!connected) {
    connected = true;
    Serial.println(F("RC3 OFF"));
  }

  int v = readENV();
  unsigned long now = millis();
  char cmd = 0;
  while (Serial.available()) {
    int c = Serial.read();
    if (c == '.') lastBeat = now;
    if (c == 'x' || c == 'X') cmd = 'x';
    if (cmd != 'x' && (c == 'p' || c == 'm' || c == 'w')) cmd = c;
  }
  if (!Serial.dtr()) { resetState(); connected = false; return; }
  if (v < 0 || cmd == 'x') {
    resetState();
    if (v < 0) { Serial.println(F("OFF CLIP")); delay(100); }
    else Serial.println(F("OFF STOP"));
    return;
  }
  if (mode != OFF && (now - startMs >= MAX_RUN_MS || (web && now - lastBeat >= 1000))) {
    resetState();
    Serial.println(F("OFF TIMEOUT"));
    return;
  }
  if (cmd == 'p') {
    resetState();
    mode = PREVIEW;
    startMs = now;
    Serial.println(F("PREVIEW"));
    return;
  }
  if (cmd == 'm' || cmd == 'w') {
    if (mode != PREVIEW || !tested || !ready || lows < LOW_BLOCKS || v > RELEASE || now - lastHit > 20000) {
      resetState();
      Serial.println(F("LOCKED"));
      return;
    }
    resetState();
    mode = LIVE;
    startMs = lastBeat = now;
    web = (cmd == 'w');
    digitalWrite(LED_BUILTIN, HIGH);
    Serial.println(F("LIVE"));
    return;
  }
  if (now - lastReport >= 100) {
    lastReport = now;
    Serial.print(F("ADC="));
    Serial.println(v);
  }
  if (mode == OFF) return;

  // Every click, including the first, must be preceded by stable relaxation.
  if (v > RELEASE) lows = 0;
  else if (lows < LOW_BLOCKS) ++lows;
  if (!ready && lows == LOW_BLOCKS && now - startMs >= 2000 && now - lastHit >= 300) {
    ready = true;
    if (mode == PREVIEW && tested) Serial.println(F("ARMABLE"));
    else Serial.println(F("READY"));
  }
  if (!ready || v < PRESS) { highs = 0; return; }
  if (highs < HIGH_BLOCKS) ++highs;
  if (highs < HIGH_BLOCKS || Serial.available()) return;  // handle pending stop first
  ready = false;
  highs = 0;
  lastHit = now;
  if (mode == PREVIEW) {
    if (tested) { resetState(); Serial.println(F("OFF EXTRA")); return; }
    tested = true;
    Serial.println(F("TEST"));
  } else if (mode == LIVE && Serial.dtr()) {
    Mouse.click(MOUSE_LEFT);
    Serial.println(F("CLICK"));
  }
}
