// Regaining Control | Arduino Leonardo | v0.4 background left click
// Protected ENV -> A0. No cursor movement, keyboard output or focus checks.
// Serial Monitor: send s to start, x to stop. The optional PC app uses w and .
#include <Mouse.h>

const int PRESS = 7, RELEASE = 4;   // ADC counts from the earlier arm test
const byte HIGH_BLOCKS = 4, LOW_BLOCKS = 16;
enum Mode { OFF, WAIT_REST, ACTIVE };
Mode mode = OFF;
bool connected = false, watchdog = false, ready = false;
byte highs = 0, lows = 0;
unsigned long quietSince, lastClick, lastBeat, lastReport;

void stopClicks() {
  mode = OFF;
  ready = watchdog = false;
  highs = lows = 0;
  digitalWrite(LED_BUILTIN, LOW);
}

int readENV() {
  int sum = 0;
  for (byte i = 0; i < 10; i++) {
    int raw = analogRead(A0);
    if (raw >= 970) return -1;   // Software stop only. Keep hardware protection.
    sum += raw;
    delay(1);
  }
  return (sum + 5) / 10;
}

void setup() {
  pinMode(LED_BUILTIN, OUTPUT);
  stopClicks();
  Serial.begin(9600);
  Mouse.begin();
}

void loop() {
  if (!Serial.dtr() || !USBDevice.configured() || USBDevice.isSuspended()) {
    stopClicks();
    connected = false;
    while (Serial.available()) Serial.read();
    delay(10);
    return;
  }
  if (!connected) {
    connected = true;
    Serial.println(F("BG4 OFF"));
  }

  bool stop = false;
  while (Serial.available()) {
    int c = Serial.read();
    if (c == 'x' || c == 'X') stop = true;
    if (c == '.') lastBeat = millis();
    if (!stop && mode == OFF && (c == 's' || c == 'w')) {
      watchdog = (c == 'w');
      mode = WAIT_REST;
      quietSince = lastBeat = lastReport = millis();
      Serial.println(F("WAIT"));
    }
  }
  if (stop) { stopClicks(); Serial.println(F("OFF STOP")); return; }
  if (mode == OFF) { delay(5); return; }

  int v = readENV();
  unsigned long now = millis();
  if (v < 0) { stopClicks(); Serial.println(F("OFF CLIP")); return; }
  if (watchdog && now - lastBeat >= 1000) {
    stopClicks(); Serial.println(F("OFF TIMEOUT")); return;
  }
  if (now - lastReport >= 200) {
    lastReport = now;
    Serial.print(F("ADC=")); Serial.println(v);
  }

  if (mode == WAIT_REST) {
    if (v > RELEASE) quietSince = now;
    if (now - quietSince < 2000) return;
    mode = ACTIVE;
    ready = true;
    digitalWrite(LED_BUILTIN, HIGH);
    Serial.println(F("LIVE"));
  }
  if (!ready) {
    lows = (v <= RELEASE) ? min(lows + 1, LOW_BLOCKS) : 0;
    if (lows >= LOW_BLOCKS && now - lastClick >= 300) ready = true;
    return;
  }
  if (v < PRESS) { highs = 0; return; }
  if (++highs < HIGH_BLOCKS) return;
  if (Serial.available() || !Serial.dtr() || !USBDevice.configured() || USBDevice.isSuspended()) {
    highs = HIGH_BLOCKS - 1;
    return;
  }
  ready = false;
  highs = lows = 0;
  lastClick = now;
  Mouse.click(MOUSE_LEFT);
  Serial.println(F("CLICK"));
}
