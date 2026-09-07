#include <Arduino.h>
#include <Adafruit_NeoPixel.h>
#include <SPI.h>

constexpr uint8_t RGB_PIN = 48;
constexpr uint8_t SD_CS = 10;
constexpr uint8_t SD_MOSI = 11;
constexpr uint8_t SD_SCK = 12;
constexpr uint8_t SD_MISO = 13;
constexpr uint32_t TEST_FREQUENCIES[] = {400000, 200000, 100000};

Adafruit_NeoPixel rgb(1, RGB_PIN, NEO_GRB + NEO_KHZ800);
bool testFailed = false;

void setLed(uint8_t red, uint8_t green, uint8_t blue) {
  rgb.setPixelColor(0, rgb.Color(red, green, blue));
  rgb.show();
}

uint8_t commandCrc(uint8_t command, uint32_t argument) {
  uint8_t frame[] = {
      static_cast<uint8_t>(0x40 | command),
      static_cast<uint8_t>(argument >> 24),
      static_cast<uint8_t>(argument >> 16),
      static_cast<uint8_t>(argument >> 8),
      static_cast<uint8_t>(argument),
  };

  uint8_t crc = 0;
  for (uint8_t value : frame) {
    for (uint8_t bit = 0; bit < 8; ++bit) {
      crc <<= 1;
      if ((value ^ crc) & 0x80) crc ^= 0x09;
      value <<= 1;
    }
  }
  return static_cast<uint8_t>((crc << 1) | 1);
}

bool waitReady(uint32_t timeoutMs = 500) {
  const uint32_t startedAt = millis();
  while (SPI.transfer(0xFF) != 0xFF) {
    if (millis() - startedAt >= timeoutMs) return false;
  }
  return true;
}

uint8_t sendSelected(uint8_t command, uint32_t argument,
                     uint8_t* extra = nullptr, size_t extraLength = 0,
                     bool waitBeforeCommand = true) {
  if (waitBeforeCommand && !waitReady()) return 0xFF;

  SPI.transfer(0x40 | command);
  SPI.transfer(argument >> 24);
  SPI.transfer(argument >> 16);
  SPI.transfer(argument >> 8);
  SPI.transfer(argument);
  SPI.transfer(commandCrc(command, argument));

  uint8_t response = 0xFF;
  for (uint8_t i = 0; i < 16 && (response & 0x80); ++i) {
    response = SPI.transfer(0xFF);
  }
  for (size_t i = 0; i < extraLength; ++i) {
    extra[i] = SPI.transfer(0xFF);
  }
  return response;
}

void printBytes(const uint8_t* bytes, size_t length) {
  for (size_t i = 0; i < length; ++i) Serial.printf("%02X", bytes[i]);
}

void beginSelected(uint32_t frequency) {
  SPI.beginTransaction(SPISettings(frequency, MSBFIRST, SPI_MODE0));
  digitalWrite(SD_CS, HIGH);
  for (uint8_t i = 0; i < 10; ++i) SPI.transfer(0xFF);
  digitalWrite(SD_CS, LOW);
}

void endSelected() {
  digitalWrite(SD_CS, HIGH);
  SPI.transfer(0xFF);
  SPI.endTransaction();
}

bool enterIdle() {
  for (uint8_t attempt = 1; attempt <= 5; ++attempt) {
    const uint8_t response = sendSelected(0, 0, nullptr, 0, false);
    Serial.printf("  CMD0  #%u: R1=0x%02X\n", attempt, response);
    if (response == 0x01) return true;
    SPI.transfer(0xFF);
  }
  return false;
}

bool trySdInitialization(uint32_t frequency) {
  Serial.printf("\n[SD init at %lu Hz, CS held LOW]\n", frequency);
  beginSelected(frequency);

  if (!enterIdle()) {
    endSelected();
    return false;
  }

  uint8_t r7[4] = {};
  const uint8_t cmd8 = sendSelected(8, 0x000001AA, r7, sizeof(r7));
  Serial.printf("  CMD8:  R1=0x%02X R7=", cmd8);
  printBytes(r7, sizeof(r7));
  Serial.println();
  if (cmd8 != 0x01 || r7[2] != 0x01 || r7[3] != 0xAA) {
    endSelected();
    return false;
  }

  uint8_t ocr[4] = {};
  const uint8_t cmd58 = sendSelected(58, 0, ocr, sizeof(ocr));
  Serial.printf("  CMD58: R1=0x%02X OCR=", cmd58);
  printBytes(ocr, sizeof(ocr));
  Serial.println();
  if (cmd58 > 0x01) {
    endSelected();
    return false;
  }

  for (uint8_t attempt = 1; attempt <= 100; ++attempt) {
    const uint8_t cmd55 = sendSelected(55, 0);
    Serial.printf("  CMD55 #%u: R1=0x%02X\n", attempt, cmd55);
    if (cmd55 != 0x01) {
      endSelected();
      return false;
    }

    const uint8_t acmd41 = sendSelected(41, 0x40000000);
    Serial.printf("  ACMD41 #%u: R1=0x%02X\n", attempt, acmd41);
    if (acmd41 == 0x00) {
      endSelected();
      return true;
    }
    if (acmd41 != 0x01) {
      endSelected();
      return false;
    }
    delay(10);
  }

  endSelected();
  return false;
}

void testCmd1Fallback() {
  Serial.println("\n[CMD1 fallback at 100000 Hz]");
  beginSelected(100000);
  if (!enterIdle()) {
    Serial.println("  CMD1 test skipped: CMD0 failed");
    endSelected();
    return;
  }

  for (uint8_t attempt = 1; attempt <= 10; ++attempt) {
    const uint8_t response = sendSelected(1, 0);
    Serial.printf("  CMD1 #%u: R1=0x%02X\n", attempt, response);
    if (response == 0x00 || response > 0x01) break;
    delay(10);
  }
  endSelected();
}

bool runCompatibilityMatrix() {
  Serial.printf("SPI pins: CS=%u SCK=%u MOSI=%u MISO=%u\n", SD_CS, SD_SCK,
                SD_MOSI, SD_MISO);
  Serial.printf("CRC self-check: CMD0=0x%02X (95), CMD8=0x%02X (87)\n",
                commandCrc(0, 0), commandCrc(8, 0x000001AA));
  Serial.println("Read-only SD SPI compatibility matrix");

  for (uint32_t frequency : TEST_FREQUENCIES) {
    if (trySdInitialization(frequency)) return true;
  }

  testCmd1Fallback();
  return false;
}

void setup() {
  pinMode(SD_CS, OUTPUT);
  digitalWrite(SD_CS, HIGH);

  Serial.begin(115200);
  rgb.begin();
  rgb.setBrightness(40);
  setLed(255, 90, 0);

  delay(1000);
  SPI.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);
  testFailed = !runCompatibilityMatrix();

  Serial.println(testFailed ? "\nCOMPATIBILITY TEST FAILED"
                            : "\nSD INITIALIZATION PASSED");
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
