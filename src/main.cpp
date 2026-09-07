#include <Arduino.h>
#include <Adafruit_NeoPixel.h>
#include <AudioFileSourceLittleFS.h>
#include <AudioGeneratorMP3.h>
#include <AudioOutputI2S.h>
#include <LittleFS.h>

constexpr uint8_t RGB_PIN = 48;
constexpr uint8_t BUTTON_PIN = 4;
constexpr uint8_t I2S_BCLK = 5;
constexpr uint8_t I2S_LRC = 6;
constexpr uint8_t I2S_DATA = 7;
constexpr float AUDIO_GAIN = 0.70F;

struct Mode {
  uint8_t red;
  uint8_t green;
  uint8_t blue;
  const char* fileName;
};

constexpr Mode MODES[] = {
    {255, 90, 20, "/cloud.mp3"},
    {0, 90, 255, "/lake.mp3"},
    {0, 190, 70, "/meadow.mp3"},
    {155, 35, 255, "/stillbay.mp3"},
};
constexpr uint8_t MODE_COUNT = sizeof(MODES) / sizeof(MODES[0]);

Adafruit_NeoPixel rgb(1, RGB_PIN, NEO_GRB + NEO_KHZ800);
AudioFileSourceLittleFS* audioFile = nullptr;
AudioGeneratorMP3* decoder = nullptr;
AudioOutputI2S* audioOutput = nullptr;

uint8_t currentMode = 0;
bool storageReady = false;
bool errorActive = false;
bool errorLedOn = false;
bool lastButtonRead = HIGH;
bool stableButton = HIGH;
uint32_t buttonChangedAt = 0;
uint32_t errorChangedAt = 0;

void setLed(uint8_t red, uint8_t green, uint8_t blue) {
  rgb.setPixelColor(0, rgb.Color(red, green, blue));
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

void updateButton() {
  const bool reading = digitalRead(BUTTON_PIN);
  if (reading != lastButtonRead) {
    lastButtonRead = reading;
    buttonChangedAt = millis();
  }
  if (reading == stableButton || millis() - buttonChangedAt < 40) return;

  stableButton = reading;
  if (stableButton == LOW) startMode((currentMode + 1) % MODE_COUNT);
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
  rgb.setBrightness(80);
  setLed(255, 90, 0);

  pinMode(BUTTON_PIN, INPUT_PULLUP);
  lastButtonRead = stableButton = digitalRead(BUTTON_PIN);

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
  audioOutput->SetGain(AUDIO_GAIN);
  startMode(0);
}

void loop() {
  updateButton();
  blinkError();
  streamAudio();
}
