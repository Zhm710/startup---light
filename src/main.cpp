#include <Arduino.h>
#include <Adafruit_NeoPixel.h>

constexpr uint8_t DATA_PIN = 18;
constexpr uint16_t LED_COUNT = 30;

Adafruit_NeoPixel strip(LED_COUNT, DATA_PIN, NEO_GRB + NEO_KHZ800);

void setup() {
  strip.begin();
  strip.setBrightness(32);
  strip.clear();
  strip.show();
}

void loop() {
  strip.setPixelColor(0, strip.Color(255, 0, 0));
  strip.show();
  delay(1000);

  strip.setPixelColor(0, strip.Color(0, 255, 0));
  strip.show();
  delay(1000);

  strip.setPixelColor(0, strip.Color(0, 0, 255));
  strip.show();
  delay(1000);
}
