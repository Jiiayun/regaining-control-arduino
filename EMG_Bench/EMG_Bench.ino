// Arduino Leonardo | one ENV channel | bench test only
// Serial Monitor: r = low, a = high, m = enable button, x = serial only
// Normally open button from D2 to GND. No button = no USB mouse clicks.
#include <Mouse.h>

const int BUTTON = 2;
int restMax = -1, onLevel = 0, offLevel = 0;
bool calibrated = false, mouseEnabled = false;
bool ready = false, buttonReady = false;
int lowCount = 0, highCount = 0;

// Average about one cycle of the 100 Hz test ripple.
int readENV() {
  int sum = 0;
  for (int i = 0; i < 10; i++) {
    sum += analogRead(A0);
    delay(1);
  }
  return sum / 10;
}

void calibrate(char command) {
  mouseEnabled = calibrated = ready = buttonReady = false;
  lowCount = highCount = 0;
  digitalWrite(LED_BUILTIN, LOW);
  int smallest = 1023, largest = 0;
  for (int i = 0; i < 90; i++) {   // About 1 second with the input held steady
    int v = readENV();
    smallest = min(smallest, v);
    largest = max(largest, v);
  }
  if (command == 'r') {
    restMax = largest;
    Serial.print("REST max="); Serial.println(restMax);
    return;
  }
  int gap = smallest - restMax;
  if (restMax < 0 || gap < 6 || largest >= 1022) {
    Serial.println("RETRY: check signal, then r low and a high");
    return;
  }
  offLevel = restMax + gap / 3;
  onLevel = restMax + 2 * gap / 3;
  calibrated = true;
  Serial.print("OK off="); Serial.print(offLevel);
  Serial.print(" on="); Serial.println(onLevel);
}

void setup() {
  pinMode(BUTTON, INPUT_PULLUP);
  pinMode(LED_BUILTIN, OUTPUT);
  Serial.begin(9600);
  Mouse.begin();
}

void loop() {
  if (!Serial) {  // Closing Serial Monitor also disarms the test
    mouseEnabled = buttonReady = ready = false;
    highCount = lowCount = 0;
    digitalWrite(LED_BUILTIN, LOW);
    return;
  }
  char cmd = Serial.available() ? Serial.read() : 0;
  if (cmd == 'r' || cmd == 'a') { calibrate(cmd); return; }
  if (cmd == 'x' || cmd == 'm') {
    mouseEnabled = (cmd == 'm' && calibrated && digitalRead(BUTTON) == HIGH);
    buttonReady = false;
    Serial.println(mouseEnabled ? "HOLD D2 AT REST" : "SERIAL ONLY");
  }

  int v = readENV();
  static unsigned long lastPrint = 0;
  if (millis() - lastPrint >= 200) {
    lastPrint = millis();
    Serial.print("ADC="); Serial.println(v);
  }
  if (!calibrated) return;

  bool held = mouseEnabled && digitalRead(BUTTON) == LOW;
  if (!held) buttonReady = false;
  lowCount  = (v <= offLevel) ? min(lowCount + 1, 6) : 0;
  highCount = (v >= onLevel)  ? min(highCount + 1, 3) : 0;
  if (lowCount == 6) {           // Return to low before each new event
    ready = true;
    buttonReady = held;
  }
  digitalWrite(LED_BUILTIN, buttonReady);
  if (ready && highCount == 3) {
    ready = false;
    if (buttonReady && digitalRead(BUTTON) == LOW) {
      Mouse.click(MOUSE_LEFT);
      Serial.println("USB CLICK");
    } else {
      Serial.println("TEST CLICK");
    }
    buttonReady = false;
    digitalWrite(LED_BUILTIN, LOW);
  }
}
