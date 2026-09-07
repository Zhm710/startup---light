#include <Arduino.h>
#include <Adafruit_NeoPixel.h>
#include <SPI.h>

constexpr uint8_t RGB_PIN = 48;
constexpr uint8_t SD_CS = 10;
constexpr uint8_t SD_MOSI = 11;
constexpr uint8_t SD_SCK = 12;
constexpr uint8_t SD_MISO = 13;
constexpr uint32_t SD_SPI_HZ = 400000;

Adafruit_NeoPixel rgb(1, RGB_PIN, NEO_GRB + NEO_KHZ800);
bool testFailed = false;

void setLed(uint8_t red, uint8_t green, uint8_t blue) {
  rgb.setPixelColor(0, rgb.Color(red, green, blue));
  rgb.show();
}

uint8_t sendCommand(uint8_t command, uint32_t argument, uint8_t crc,
                    uint8_t* extra = nullptr, size_t extraLength = 0,
                    bool waitUntilReady = true) {
  SPI.beginTransaction(SPISettings(SD_SPI_HZ, MSBFIRST, SPI_MODE0));

  digitalWrite(SD_CS, HIGH);
  SPI.transfer(0xFF);
  digitalWrite(SD_CS, LOW);

  if (waitUntilReady) {
    const uint32_t readyStartedAt = millis();
    while (SPI.transfer(0xFF) != 0xFF) {
      if (millis() - readyStartedAt >= 500) {
        Serial.printf("Card stayed busy before CMD%u\n", command);
        digitalWrite(SD_CS, HIGH);
        SPI.transfer(0xFF);
        SPI.endTransaction();
        return 0xFF;
      }
    }
  }

  SPI.transfer(0x40 | command);
  SPI.transfer(argument >> 24);
  SPI.transfer(argument >> 16);
  SPI.transfer(argument >> 8);
  SPI.transfer(argument);
  SPI.transfer(crc);

  uint8_t response = 0xFF;
  for (uint8_t i = 0; i < 16 && (response & 0x80); ++i) {
    response = SPI.transfer(0xFF);
  }

  for (size_t i = 0; i < extraLength; ++i) {
    extra[i] = SPI.transfer(0xFF);
  }

  digitalWrite(SD_CS, HIGH);
  SPI.transfer(0xFF);
  SPI.endTransaction();
  return response;
}

void printBytes(const uint8_t* bytes, size_t length) {
  for (size_t i = 0; i < length; ++i) {
    Serial.printf("%02X", bytes[i]);
  }
}

bool runSdHandshake() {
  Serial.printf("SPI pins: CS=%u SCK=%u MOSI=%u MISO=%u, clock=%lu Hz\n",
                SD_CS, SD_SCK, SD_MOSI, SD_MISO, SD_SPI_HZ);
  Serial.println("Read-only raw SD SPI handshake");

  // SD cards need at least 74 clock pulses with CS high after power-up.
  SPI.beginTransaction(SPISettings(SD_SPI_HZ, MSBFIRST, SPI_MODE0));
  digitalWrite(SD_CS, HIGH);
  for (uint8_t i = 0; i < 10; ++i) {
    SPI.transfer(0xFF);
  }
  SPI.endTransaction();

  uint8_t cmd0 = 0xFF;
  for (uint8_t attempt = 1; attempt <= 5 && cmd0 != 0x01; ++attempt) {
    cmd0 = sendCommand(0, 0, 0x95, nullptr, 0, false);
    Serial.printf("CMD0 attempt %u: R1=0x%02X (expected 0x01)\n", attempt,
                  cmd0);
    delay(20);
  }
  if (cmd0 != 0x01) return false;

  uint8_t r7[4] = {};
  const uint8_t cmd8 = sendCommand(8, 0x000001AA, 0x87, r7, sizeof(r7));
  Serial.printf("CMD8  R1=0x%02X R7=", cmd8);
  printBytes(r7, sizeof(r7));
  Serial.println(" (expected 000001AA)");
  if (cmd8 != 0x01 || r7[2] != 0x01 || r7[3] != 0xAA) return false;

  uint8_t ocr[4] = {};
  const uint8_t cmd58 = sendCommand(58, 0, 0x01, ocr, sizeof(ocr));
  Serial.printf("CMD58 R1=0x%02X OCR=", cmd58);
  printBytes(ocr, sizeof(ocr));
  Serial.println();
  if (cmd58 > 0x01) return false;

  for (uint8_t attempt = 1; attempt <= 100; ++attempt) {
    const uint8_t cmd55 = sendCommand(55, 0, 0x01);
    Serial.printf("CMD55 attempt %u: R1=0x%02X\n", attempt, cmd55);
    if (cmd55 != 0x01) return false;

    const uint8_t acmd41 = sendCommand(41, 0x40000000, 0x01);
    Serial.printf("ACMD41 attempt %u: R1=0x%02X\n", attempt, acmd41);
    if (acmd41 == 0x00) return true;
    if (acmd41 != 0x01) return false;
    delay(10);
  }

  return false;
}

void setup() {
  Serial.begin(115200);

  rgb.begin();
  rgb.setBrightness(40);
  setLed(255, 90, 0);

  pinMode(SD_CS, OUTPUT);
  digitalWrite(SD_CS, HIGH);
  delay(1000);
  SPI.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);

  testFailed = !runSdHandshake();
  Serial.println(testFailed ? "RAW SD TEST FAILED" : "RAW SD TEST PASSED");
  if (!testFailed) setLed(0, 255, 0);
}

void loop() {
  if (!testFailed) return;

  static bool ledOn = false;
  static uint32_t changedAt = 0;
  if (millis() - changedAt >= 500) {
    changedAt = millis();
    ledOn = !ledOn;
    setLed(ledOn ? 255 : 0, 0, 0);
  }
}
