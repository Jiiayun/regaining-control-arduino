// Leonardo v0.2.0-test | A0 envelope | bench learning prototype (OpenAI Codex)
// Serial Monitor, 9600 baud. c = calibrate, m = enable for 60 s, x = stop.
// No D2 button. Keep the monitor open. Never arm over an unintended target.
#include <Mouse.h>

enum Mode { IDLE, REST, CHANGE_LEVEL, ACTIVE_CAL, PREVIEW, LIVE };
Mode mode = IDLE;
bool connected = false, ready = false, tested = false;
int restMax = 0, offLevel = 0, onLevel = 0;
int lowCount = 0, highCount = 0, count = 0, good = 0;
long total = 0;
unsigned long started = 0, lastPrint = 0, lastClick = 0;

void stopControl() {
  mode = IDLE;
  ready = tested = false;
  lowCount = highCount = 0;
  digitalWrite(LED_BUILTIN, LOW);
}

// Average about 10 ms. Stop on a full-scale sample, even if the mean is low.
int readENV() {
  int sum = 0;
  for (int i = 0; i < 10; ++i) {
    int raw = analogRead(A0);
    if (raw >= 1022) return -1;
    sum += raw;
    delay(1);
  }
  return (sum + 5) / 10;
}

void setup() {
  pinMode(LED_BUILTIN, OUTPUT);
  stopControl();
  Serial.begin(9600);
  Mouse.begin();
}

void loop() {
  if (!Serial.dtr()) {
    stopControl();
    connected = false;
    delay(10);
    return;
  }
  if (!connected) {
    connected = true;
    Serial.println(F("OFF | Set LOW and send c to calibrate. x stops."));
  }

  int v = readENV();
  unsigned long now = millis();
  char cmd = 0;
  while (Serial.available()) {
    int ch = Serial.read();
    if (ch == 'x' || ch == 'X') cmd = 'x';  // Stop overrides queued commands.
    if (cmd != 'x' && (ch == 'c' || ch == 'm')) cmd = ch;
  }
  if (!Serial.dtr() || cmd == 'x' || v < 0) {
    stopControl();
    if (cmd == 'x') Serial.println(F("OFF | Send c to restart."));
    if (v < 0) {
      Serial.println(F("OFF | A0 clipping. Check input before retrying."));
      delay(200);
    }
    return;
  }
  if (cmd == 'c') {
    stopControl();
    restMax = 0;
    mode = REST;
    started = now;
    Serial.println(F("LOW | Keep the signal low for 1.5 s."));
    return;
  }
  if (mode == REST) {
    if (v > restMax) restMax = v;
    if (now - started >= 1500) {
      mode = CHANGE_LEVEL;
      started = now;
      Serial.println(F("HIGH | Switch to high now. Hold until TEST."));
    }
    return;
  }
  if (mode == CHANGE_LEVEL) {
    if (now - started < 2500) return;
    mode = ACTIVE_CAL;
    started = now;
    count = good = 0;
    total = 0;
  }
  if (mode == ACTIVE_CAL) {
    total += v;
    ++count;
    if (v >= restMax + 4) ++good;
    if (now - started < 1500) return;
    int gap = total / count - restMax;
    if (count < 60 || gap < 6 || good * 4 < count * 3) {
      stopControl();
      Serial.println(F("RETRY | Levels too close or unstable. Set LOW and send c."));
      return;
    }
    offLevel = restMax + gap / 3;
    onLevel = restMax + 2 * gap / 3;
    mode = PREVIEW;
    Serial.print(F("TEST | Try LOW -> HIGH -> LOW. off="));
    Serial.print(offLevel);
    Serial.print(F(" on="));
    Serial.println(onLevel);
    return;
  }

  if (mode == LIVE && now - started >= 60000UL) {
    stopControl();
    Serial.println(F("OFF | 60 s finished. Send c to restart."));
    return;
  }
  if (cmd == 'm' && mode != LIVE) {
    if (mode != PREVIEW || !tested || !ready || v > offLevel) {
      Serial.println(F("LOCKED | Complete a TEST CLICK and return to LOW first."));
      return;
    }
    mode = LIVE;
    started = now;
    ready = false;
    lowCount = highCount = 0;
    digitalWrite(LED_BUILTIN, HIGH);
    Serial.println(F("LIVE | Keep LOW for 2 s. x stops. Auto-stop in 60 s."));
  }
  if (now - lastPrint >= 250) {
    lastPrint = now;
    Serial.print(F("ADC="));
    Serial.println(v);
  }
  if (mode == IDLE || (mode == LIVE && now - started < 2000)) return;

  // Require a stable release before every click, including the first one.
  if (v > offLevel) lowCount = 0;
  else if (lowCount < 10) ++lowCount;
  if (lowCount == 10 && now - lastClick >= 250) ready = true;
  if (!ready || v < onLevel) highCount = 0;
  else ++highCount;
  if (highCount < 3) return;
  ready = false;
  highCount = 0;
  lastClick = now;
  if (mode == PREVIEW) {
    tested = true;
    Serial.println(F("TEST CLICK | Return to LOW. Send m for real clicks."));
  } else if (mode == LIVE && Serial.dtr() && !Serial.available()) {
    Mouse.click(MOUSE_LEFT);
    Serial.println(F("USB CLICK SENT"));
  }
}
