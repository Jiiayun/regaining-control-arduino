#include <Mouse.h>

const int LEFT_PIN   = A0; // Left channel envelope (TP6 / ENV)
const int RIGHT_PIN  = A1; // Right channel envelope (TP6 / ENV)
const int ENABLE_PIN = 2;  // 3-pin SPDT switch (3.3V = RUN, GND = STOP)

const int THRESH_LEFT  = 7; // Calibrate individually on the real arm
const int THRESH_RIGHT = 7; // Calibrate individually on the real arm
const int MOVE_SPEED   = 4; // Pixels per ~12 ms step (~330 px/s)

void setup() {
  pinMode(ENABLE_PIN, INPUT);
  Mouse.begin();
}

void loop() {
  if (digitalRead(ENABLE_PIN) != HIGH) {
    delay(10);
    return;
  }

  // Interleaved 10-sample average (~12 ms total for both channels)
  int leftSum = 0, rightSum = 0;
  for (int i = 0; i < 10; i++) {
    leftSum  += analogRead(LEFT_PIN);
    rightSum += analogRead(RIGHT_PIN);
    delay(1);
  }
  int leftVal  = (leftSum  + 5) / 10;
  int rightVal = (rightSum + 5) / 10;

  // Compare margin above threshold so unequal baselines/thresholds stay fair
  int leftExcess  = leftVal  - THRESH_LEFT;
  int rightExcess = rightVal - THRESH_RIGHT;

  if (leftExcess >= 0 || rightExcess >= 0) {
    if (leftExcess > rightExcess) {
      Mouse.move(-MOVE_SPEED, 0, 0); // Move left
    } else if (rightExcess > leftExcess) {
      Mouse.move(MOVE_SPEED, 0, 0);  // Move right
    }
    // Exact tie: hold still rather than biasing right
  }
}
