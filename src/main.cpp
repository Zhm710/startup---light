#include <Arduino.h>

namespace {
constexpr uint32_t kSerialBaud = 115200;
constexpr uint32_t kStatusIntervalMs = 5000;
uint32_t lastStatusMs = 0;
}  // namespace

void setup() {
  Serial.begin(kSerialBaud);
  delay(500);

  Serial.println();
  Serial.println("ESP32-S3 project scaffold started.");
  Serial.println("External WS2812B output is intentionally disabled.");
  Serial.println("Confirm the board, data pin, and 5 V power wiring before enabling it.");
}

void loop() {
  const uint32_t now = millis();
  if (now - lastStatusMs >= kStatusIntervalMs) {
    lastStatusMs = now;
    Serial.println("Waiting for hardware configuration...");
  }

  delay(10);
}

