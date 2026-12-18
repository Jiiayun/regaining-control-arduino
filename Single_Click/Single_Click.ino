#include <Mouse.h>

const int EMG_PIN    = A0; // Envelope output (TP6 / ENV)
const int ENABLE_PIN = 2;  // 3-pin SPDT switch (3.3V = RUN, GND = STOP)

const int PRESS       = 7;    // Trigger threshold (ADC counts)
const int RELEASE     = 4;    // Release threshold (hysteresis)
const int CLIP_LIMIT  = 970;  // Software clip stop (~4.74 V)
const int HIGH_BLOCKS = 4;    // 4 consecutive blocks >= 7 to click
const int LOW_BLOCKS  = 16;   // 16 consecutive blocks <= 4 to re-arm
const unsigned long START_REST_MS = 2000; // Initial rest at <= 4 for 2 s
const unsigned long COOLDOWN_MS   = 300;  // Minimum gap between clicks

bool live = false, ready = false, fault = false;
int highCount = 0, lowCount = 0;
unsigned long restSince = 0, lastClick = 0;

int readBlock() {
  int sum = 0;
  for (int i = 0; i < 10; i++) {
    int raw = analogRead(EMG_PIN);
    if (raw >= CLIP_LIMIT) return -1; // Stop if any sample >= 970
    sum += raw;
    delay(1);
  }
  return (sum + 5) / 10;              // Rounded 10-sample average (~11 ms)
}

void resetState(unsigned long now) {
  live = ready = false;
  highCount = lowCount = 0;
  restSince = now;
}

void setup() {
  pinMode(ENABLE_PIN, INPUT);
  Mouse.begin();
}

void loop() {
  unsigned long now = millis();

  // Switch OFF disables clicks, clears any clip fault, and resets 2 s rest
  if (digitalRead(ENABLE_PIN) != HIGH) {
    fault = false;
    resetState(now);
    delay(10);
    return;
  }
  if (fault) { delay(10); return; }

  int emg = readBlock();
  now = millis();
  if (emg < 0) {                      // Clip stop: toggle D2 OFF/ON to resume
    fault = true;
    resetState(now);
    return;
  }

  // 1. Start: require continuous rest at <= 4 for 2 s
  if (!live) {
    if (emg > RELEASE) restSince = now;
    if (now - restSince >= START_REST_MS) live = ready = true;
    return;
  }

  // 2. Wait for release: 16 blocks <= 4 and >= 300 ms since last click
  if (!ready) {
    lowCount = (emg <= RELEASE) ? min(lowCount + 1, LOW_BLOCKS) : 0;
    if (lowCount >= LOW_BLOCKS && (now - lastClick >= COOLDOWN_MS)) {
      ready = true;
      lowCount = 0;
    }
    return;
  }

  // 3. Trigger one left click after 4 consecutive blocks >= 7
  if (emg >= PRESS) {
    if (++highCount >= HIGH_BLOCKS) {
      Mouse.click(MOUSE_LEFT);
      ready = false;
      highCount = 0;
      lastClick = now;
    }
  } else {
    highCount = 0;
  }
}
