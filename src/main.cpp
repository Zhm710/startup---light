#include <Arduino.h>
#include <Adafruit_NeoPixel.h>
#include <AudioFileSourceLittleFS.h>
#include <AudioGeneratorMP3.h>
#include <AudioOutputI2S.h>
#include <LittleFS.h>

constexpr uint8_t RGB_PIN = 18;
constexpr uint16_t RGB_COUNT = 12;
constexpr uint8_t BRIGHTNESS_TOUCH_PIN = 1;
constexpr uint8_t VOLUME_TOUCH_PIN = 2;
constexpr uint8_t MODE_TOUCH_PIN = 8;
constexpr uint8_t I2S_BCLK = 5;
constexpr uint8_t I2S_LRC = 6;
constexpr uint8_t I2S_DATA = 7;

constexpr uint8_t BRIGHTNESS_LEVELS[] = {25, 80, 180};
constexpr float VOLUME_LEVELS[] = {0.35F, 0.70F, 1.00F};
constexpr uint8_t LEVEL_COUNT = 3;
constexpr uint32_t TOUCH_SETTLE_MS = 1000;
constexpr uint32_t TOUCH_SAMPLE_MS = 20;
constexpr uint32_t TOUCH_DEBOUNCE_MS = 50;

struct Mode {
  uint8_t red;
  uint8_t green;
  uint8_t blue;
  const char* fileName;
};

struct TouchKey {
  explicit TouchKey(uint8_t touchPin) : pin(touchPin) {}

  uint8_t pin;
  uint32_t baseline = 0;
  uint32_t changedAt = 0;
  bool sampled = false;
  bool pressed = false;
};

constexpr Mode MODES[] = {
    {255, 90, 20, "/cloud.mp3"},
    {0, 90, 255, "/lake.mp3"},
    {0, 190, 70, "/meadow.mp3"},
    {155, 35, 255, "/stillbay.mp3"},
};
constexpr uint8_t MODE_COUNT = sizeof(MODES) / sizeof(MODES[0]);

Adafruit_NeoPixel rgb(RGB_COUNT, RGB_PIN, NEO_GRB + NEO_KHZ800);
AudioFileSourceLittleFS* audioFile = nullptr;
AudioGeneratorMP3* decoder = nullptr;
AudioOutputI2S* audioOutput = nullptr;

uint8_t currentMode = 0;
uint8_t brightnessLevel = 1;
uint8_t volumeLevel = 1;
bool storageReady = false;
bool errorActive = false;
bool errorLedOn = false;
uint32_t errorChangedAt = 0;
uint32_t touchSampledAt = 0;

TouchKey brightnessTouch{BRIGHTNESS_TOUCH_PIN};
TouchKey volumeTouch{VOLUME_TOUCH_PIN};
TouchKey modeTouch{MODE_TOUCH_PIN};

void setLed(uint8_t red, uint8_t green, uint8_t blue) {
  rgb.fill(rgb.Color(red, green, blue));
  rgb.show();
}

void stopAudio() {
  if (decoder != nullptr) {
    decoder->stop();
    delete decoder;
    decoder = nullptr;
  }
  if (audioFile != nullptr) {
    audioFile->close();
    delete audioFile;
    audioFile = nullptr;
  }
}

void showError(const char* message) {
  stopAudio();
  errorActive = true;
  errorLedOn = true;
  errorChangedAt = millis();
  setLed(255, 0, 0);
  Serial.printf("ERROR: %s\n", message);
}

bool startMode(uint8_t index) {
  stopAudio();
  currentMode = index;
  const Mode& mode = MODES[currentMode];
  setLed(mode.red, mode.green, mode.blue);

  if (!storageReady || audioOutput == nullptr) {
    showError("audio system is not ready");
    return false;
  }
  if (!LittleFS.exists(mode.fileName)) {
    showError("MP3 file is missing");
    return false;
  }

  audioFile = new AudioFileSourceLittleFS(mode.fileName);
  decoder = new AudioGeneratorMP3();
  if (!decoder->begin(audioFile, audioOutput)) {
    showError("MP3 decoder failed to start");
    return false;
  }

  errorActive = false;
  Serial.printf("Mode %u: %s\n", currentMode + 1, mode.fileName);
  return true;
}

void streamAudio() {
  if (errorActive || decoder == nullptr) return;

  if (decoder->isRunning() && decoder->loop()) return;

  Serial.printf("Looping: %s\n", MODES[currentMode].fileName);
  startMode(currentMode);
}

void calibrateTouch(TouchKey& key) {
  uint64_t total = 0;
  for (uint8_t i = 0; i < 16; ++i) {
    total += touchRead(key.pin);
    delay(5);
  }
  key.baseline = total / 16;
  Serial.printf("Touch GPIO%u baseline: %u\n", key.pin, key.baseline);
}

bool touched(TouchKey& key) {
  const uint32_t value = touchRead(key.pin);
  const uint32_t proportionalDelta = key.baseline / 4;
  const uint32_t pressDelta = proportionalDelta > 800 ? proportionalDelta : 800;
  const uint32_t releaseDelta = pressDelta / 2;
  const bool sample = value > key.baseline +
                                  (key.pressed ? releaseDelta : pressDelta);

  if (!key.pressed && !sample) {
    key.baseline = (key.baseline * 31 + value) / 32;
  }
  if (sample != key.sampled) {
    key.sampled = sample;
    key.changedAt = millis();
  }
  if (sample == key.pressed || millis() - key.changedAt < TOUCH_DEBOUNCE_MS) {
    return false;
  }

  key.pressed = sample;
  return key.pressed;
}

void updateTouches() {
  if (millis() - touchSampledAt < TOUCH_SAMPLE_MS) return;
  touchSampledAt = millis();

  if (touched(brightnessTouch)) {
    brightnessLevel = (brightnessLevel + 1) % LEVEL_COUNT;
    rgb.setBrightness(BRIGHTNESS_LEVELS[brightnessLevel]);
    if (!errorActive) {
      const Mode& mode = MODES[currentMode];
      setLed(mode.red, mode.green, mode.blue);
    }
    Serial.printf("Brightness: %u / 255\n", BRIGHTNESS_LEVELS[brightnessLevel]);
  }

  if (touched(volumeTouch)) {
    volumeLevel = (volumeLevel + 1) % LEVEL_COUNT;
    if (audioOutput != nullptr) audioOutput->SetGain(VOLUME_LEVELS[volumeLevel]);
    Serial.printf("Volume: %.0f%%\n", VOLUME_LEVELS[volumeLevel] * 100);
  }

  if (touched(modeTouch)) {
    startMode((currentMode + 1) % MODE_COUNT);
  }
}

void blinkError() {
  if (!errorActive || millis() - errorChangedAt < 250) return;
  errorChangedAt = millis();
  errorLedOn = !errorLedOn;
  setLed(errorLedOn ? 255 : 0, 0, 0);
}

void setup() {
  Serial.begin(115200);

  rgb.begin();
  rgb.setBrightness(BRIGHTNESS_LEVELS[brightnessLevel]);
  setLed(255, 90, 0);

  Serial.println("Keep hands away while touch keys calibrate...");
  delay(TOUCH_SETTLE_MS);
  calibrateTouch(brightnessTouch);
  calibrateTouch(volumeTouch);
  calibrateTouch(modeTouch);

  storageReady = LittleFS.begin(false, "/littlefs", 10, "littlefs");
  if (!storageReady) {
    showError("LittleFS mount failed");
    return;
  }

  Serial.printf("LittleFS: %u / %u bytes used\n",
                static_cast<unsigned>(LittleFS.usedBytes()),
                static_cast<unsigned>(LittleFS.totalBytes()));

  audioOutput = new AudioOutputI2S();
  audioOutput->SetPinout(I2S_BCLK, I2S_LRC, I2S_DATA);
  audioOutput->SetGain(VOLUME_LEVELS[volumeLevel]);
  startMode(0);
}

void loop() {
  updateTouches();
  blinkError();
  streamAudio();
}
