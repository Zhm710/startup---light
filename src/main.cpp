#include <Arduino.h>
#include <Adafruit_NeoPixel.h>

namespace {
constexpr uint32_t kSerialBaud = 115200;
constexpr int16_t kLedDataPin = 18;
constexpr uint16_t kLedCount = 30;
constexpr uint8_t kBrightness = 32;  // 32/255: deliberately low for the first test.
constexpr uint32_t kStepIntervalMs = 120;

Adafruit_NeoPixel strip(kLedCount, kLedDataPin, NEO_GRB + NEO_KHZ800);

struct RgbColor {
  uint8_t red;
  uint8_t green;
  uint8_t blue;
  const char* name;
};

// Change these RGB values to try different colors.
constexpr RgbColor kColors[] = {
    {255, 0, 0, "red"},
    {0, 255, 0, "green"},
    {0, 0, 255, "blue"},
};

constexpr size_t kColorCount = sizeof(kColors) / sizeof(kColors[0]);

uint16_t pixelIndex = 0;
size_t colorIndex = 0;
uint32_t lastStepMs = 0;

void showSinglePixel(uint16_t index, const RgbColor& color) {
  strip.clear();
  strip.setPixelColor(index, strip.Color(color.red, color.green, color.blue));
  strip.show();
}
}  // namespace

void setup() {
  Serial.begin(kSerialBaud);
  delay(500);

  strip.begin();
  strip.setBrightness(kBrightness);
  strip.clear();
  strip.show();

  Serial.println();
  Serial.println("WS2812B low-current feasibility test started.");
  Serial.printf("GPIO=%d, LEDs=%u, brightness=%u/255\n", kLedDataPin, kLedCount,
                kBrightness);
  Serial.println("Only one LED is commanded on at a time.");
}

void loop() {
  const uint32_t now = millis();
  if (now - lastStepMs < kStepIntervalMs) {
    delay(1);
    return;
  }

  lastStepMs = now;
  showSinglePixel(pixelIndex, kColors[colorIndex]);

  ++pixelIndex;
  if (pixelIndex >= kLedCount) {
    pixelIndex = 0;
    colorIndex = (colorIndex + 1) % kColorCount;
    Serial.printf("Next color: %s\n", kColors[colorIndex].name);
  }
}
