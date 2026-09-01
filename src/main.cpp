#include <Arduino.h>
#include <Adafruit_NeoPixel.h>
#include <SD.h>
#include <SPI.h>

// ESP32-S3 board pins
constexpr uint8_t RGB_PIN = 48;
constexpr uint8_t SD_CS = 10;
constexpr uint8_t SD_MOSI = 11;
constexpr uint8_t SD_SCK = 12;
constexpr uint8_t SD_MISO = 13;

Adafruit_NeoPixel rgb(1, RGB_PIN, NEO_GRB + NEO_KHZ800);
bool sdFailed = false;

void setLed(uint8_t red, uint8_t green, uint8_t blue) {
  rgb.setPixelColor(0, rgb.Color(red, green, blue));
  rgb.show();
}

void setup() {
  Serial.begin(115200);

  rgb.begin();
  rgb.setBrightness(40);
  setLed(255, 90, 0);  // Orange: testing

  pinMode(SD_CS, OUTPUT);
  digitalWrite(SD_CS, HIGH);
  delay(1000);

  SPI.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);
  SPI.setDataMode(SPI_MODE0);

  Serial.println("Starting SD card test...");
  if (!SD.begin(SD_CS, SPI, 4000000) || SD.cardType() == CARD_NONE) {
    Serial.println("SD card test FAILED");
    sdFailed = true;
    return;
  }

  Serial.printf("SD card detected: %llu MB\n", SD.cardSize() / (1024ULL * 1024ULL));
  setLed(0, 255, 0);  // Green: card detected
}

void loop() {
  if (!sdFailed) return;

  static bool ledOn = false;
  static uint32_t changedAt = 0;

  if (millis() - changedAt >= 500) {
    changedAt = millis();
    ledOn = !ledOn;
    setLed(ledOn ? 255 : 0, 0, 0);  // Flashing red: test failed
  }
}
