#include <Arduino.h>

#define DRV_SLEEP_PIN 5
#define DRV_IN1_PIN 6
#define DRV_IN2_PIN 7

void drive(int in1, int in2, const char *label, int duration) {
  digitalWrite(DRV_IN1_PIN, in1);
  digitalWrite(DRV_IN2_PIN, in2);
  Serial.println(label);
  delay(duration);
}

void setup() {
  Serial.begin(115200);
  pinMode(DRV_SLEEP_PIN, OUTPUT);
  pinMode(DRV_IN1_PIN, OUTPUT);
  pinMode(DRV_IN2_PIN, OUTPUT);
  digitalWrite(DRV_SLEEP_PIN, HIGH);
}

void loop() {
  drive(HIGH, LOW, "OUT1 HIGH, OUT2 LOW", 1000);
  drive(LOW, LOW, "Stop", 2000);
  drive(LOW, HIGH, "OUT1 LOW, OUT2 HIGH", 1000);
  drive(LOW, LOW, "Stop", 2000);
}
