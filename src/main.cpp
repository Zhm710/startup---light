#include <Arduino.h>
#include <Adafruit_NeoPixel.h>
#include <SD.h>
#include <SPI.h>
#include <cstring>
#include <driver/i2s.h>

namespace Pins {
constexpr uint8_t kRgb = 48;
constexpr uint8_t kButton = 4;

constexpr uint8_t kI2sBclk = 5;
constexpr uint8_t kI2sLrc = 6;
constexpr uint8_t kI2sData = 7;

constexpr uint8_t kSdCs = 10;
constexpr uint8_t kSdMosi = 11;
constexpr uint8_t kSdSck = 12;
constexpr uint8_t kSdMiso = 13;
}  // namespace Pins

namespace Audio {
constexpr uint32_t kSampleRate = 32000;
constexpr int32_t kVolumePercent = 25;
constexpr size_t kMonoSamplesPerBlock = 256;
constexpr i2s_port_t kPort = I2S_NUM_0;
}  // namespace Audio

struct Mode {
  uint8_t red;
  uint8_t green;
  uint8_t blue;
  const char *name;
  const char *fileName;
};

constexpr Mode kModes[] = {
    {255, 90, 20, "orange + fire", "/01_fire.wav"},
    {0, 90, 255, "blue + rain", "/02_rain.wav"},
    {0, 190, 70, "green + forest", "/03_forest.wav"},
    {155, 35, 255, "purple + white noise", "/04_white.wav"},
};
constexpr size_t kModeCount = sizeof(kModes) / sizeof(kModes[0]);

Adafruit_NeoPixel rgb(1, Pins::kRgb, NEO_GRB + NEO_KHZ800);
File audioFile;

int16_t monoBuffer[Audio::kMonoSamplesPerBlock];
int16_t stereoBuffer[Audio::kMonoSamplesPerBlock * 2];

uint8_t currentMode = 0;
uint32_t audioDataStart = 0;
uint32_t audioDataSize = 0;
uint32_t audioBytesPlayed = 0;

bool i2sReady = false;
bool sdReady = false;
bool audioPlaying = false;
bool errorActive = false;
bool errorLedOn = false;

bool lastButtonReading = HIGH;
bool stableButtonState = HIGH;
uint32_t buttonChangedAt = 0;
uint32_t errorBlinkAt = 0;

void setRgb(uint8_t red, uint8_t green, uint8_t blue) {
  rgb.setPixelColor(0, rgb.Color(red, green, blue));
  rgb.show();
}

void showModeColor(const Mode &mode) {
  setRgb(mode.red, mode.green, mode.blue);
}

bool readExact(File &file, void *destination, size_t length) {
  return file.read(static_cast<uint8_t *>(destination), length) == length;
}

bool readUint16(File &file, uint16_t &value) {
  uint8_t bytes[2];
  if (!readExact(file, bytes, sizeof(bytes))) {
    return false;
  }

  value = static_cast<uint16_t>(bytes[0]) |
          (static_cast<uint16_t>(bytes[1]) << 8);
  return true;
}

bool readUint32(File &file, uint32_t &value) {
  uint8_t bytes[4];
  if (!readExact(file, bytes, sizeof(bytes))) {
    return false;
  }

  value = static_cast<uint32_t>(bytes[0]) |
          (static_cast<uint32_t>(bytes[1]) << 8) |
          (static_cast<uint32_t>(bytes[2]) << 16) |
          (static_cast<uint32_t>(bytes[3]) << 24);
  return true;
}

bool parseWav(File &file, uint32_t &dataStart, uint32_t &dataSize) {
  char riffId[4];
  char waveId[4];
  uint32_t riffSize = 0;

  if (!readExact(file, riffId, sizeof(riffId)) ||
      !readUint32(file, riffSize) ||
      !readExact(file, waveId, sizeof(waveId)) ||
      std::memcmp(riffId, "RIFF", 4) != 0 ||
      std::memcmp(waveId, "WAVE", 4) != 0) {
    Serial.println("WAV error: missing RIFF/WAVE header");
    return false;
  }
  (void)riffSize;

  bool formatFound = false;
  bool dataFound = false;
  const uint32_t fileSize = file.size();

  while (file.position() + 8 <= fileSize) {
    char chunkId[4];
    uint32_t chunkSize = 0;
    if (!readExact(file, chunkId, sizeof(chunkId)) ||
        !readUint32(file, chunkSize)) {
      break;
    }

    const uint32_t chunkStart = file.position();
    const uint64_t nextChunk = static_cast<uint64_t>(chunkStart) +
                               chunkSize + (chunkSize & 1U);
    if (nextChunk > fileSize) {
      Serial.println("WAV error: damaged chunk length");
      return false;
    }

    if (std::memcmp(chunkId, "fmt ", 4) == 0) {
      uint16_t audioFormat = 0;
      uint16_t channelCount = 0;
      uint32_t sampleRate = 0;
      uint32_t byteRate = 0;
      uint16_t blockAlign = 0;
      uint16_t bitsPerSample = 0;

      if (chunkSize < 16 ||
          !readUint16(file, audioFormat) ||
          !readUint16(file, channelCount) ||
          !readUint32(file, sampleRate) ||
          !readUint32(file, byteRate) ||
          !readUint16(file, blockAlign) ||
          !readUint16(file, bitsPerSample)) {
        Serial.println("WAV error: damaged fmt chunk");
        return false;
      }

      formatFound = audioFormat == 1 && channelCount == 1 &&
                    sampleRate == Audio::kSampleRate &&
                    bitsPerSample == 16 && blockAlign == 2 &&
                    byteRate == Audio::kSampleRate * 2;
      if (!formatFound) {
        Serial.println("WAV error: use PCM, mono, 16-bit, 32000 Hz");
        return false;
      }
    } else if (std::memcmp(chunkId, "data", 4) == 0) {
      dataStart = chunkStart;
      dataSize = chunkSize;
      dataFound = dataSize >= 2 && (dataSize % 2 == 0);
      if (!dataFound) {
        Serial.println("WAV error: invalid audio data size");
        return false;
      }
    }

    if (formatFound && dataFound) {
      return true;
    }

    if (!file.seek(static_cast<uint32_t>(nextChunk))) {
      Serial.println("WAV error: cannot seek to next chunk");
      return false;
    }
  }

  Serial.println("WAV error: fmt or data chunk missing");
  return false;
}

bool beginI2s() {
  i2s_config_t config = {};
  config.mode = static_cast<i2s_mode_t>(I2S_MODE_MASTER | I2S_MODE_TX);
  config.sample_rate = Audio::kSampleRate;
  config.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
  config.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;
  config.communication_format = I2S_COMM_FORMAT_STAND_I2S;
  config.intr_alloc_flags = ESP_INTR_FLAG_LEVEL1;
  config.dma_buf_count = 8;
  config.dma_buf_len = Audio::kMonoSamplesPerBlock;
  config.use_apll = false;
  config.tx_desc_auto_clear = true;
  config.fixed_mclk = 0;
  config.mclk_multiple = I2S_MCLK_MULTIPLE_DEFAULT;
  config.bits_per_chan = I2S_BITS_PER_CHAN_DEFAULT;

  if (i2s_driver_install(Audio::kPort, &config, 0, nullptr) != ESP_OK) {
    Serial.println("I2S error: driver install failed");
    return false;
  }

  i2s_pin_config_t pins = {};
  pins.mck_io_num = I2S_PIN_NO_CHANGE;
  pins.bck_io_num = Pins::kI2sBclk;
  pins.ws_io_num = Pins::kI2sLrc;
  pins.data_out_num = Pins::kI2sData;
  pins.data_in_num = I2S_PIN_NO_CHANGE;

  if (i2s_set_pin(Audio::kPort, &pins) != ESP_OK) {
    Serial.println("I2S error: pin setup failed");
    i2s_driver_uninstall(Audio::kPort);
    return false;
  }

  i2s_zero_dma_buffer(Audio::kPort);
  return true;
}

bool mountSdCard() {
  if (sdReady) {
    return true;
  }

  sdReady = SD.begin(Pins::kSdCs, SPI, 4000000) &&
            SD.cardType() != CARD_NONE;
  if (!sdReady) {
    SD.end();
    Serial.println("SD error: card mount failed");
  }
  return sdReady;
}

void stopAudio() {
  audioPlaying = false;
  if (audioFile) {
    audioFile.close();
  }
  if (i2sReady) {
    i2s_zero_dma_buffer(Audio::kPort);
  }
}

void enterError(const char *message) {
  stopAudio();
  errorActive = true;
  errorLedOn = true;
  errorBlinkAt = millis();
  setRgb(255, 0, 0);
  Serial.printf("ERROR: %s\n", message);
}

void startMode(uint8_t modeIndex) {
  stopAudio();
  currentMode = modeIndex;
  showModeColor(kModes[currentMode]);

  if (!i2sReady) {
    enterError("I2S is unavailable");
    return;
  }

  if (!mountSdCard()) {
    enterError("SD card is unavailable");
    return;
  }

  audioFile = SD.open(kModes[currentMode].fileName, FILE_READ);
  if (!audioFile) {
    sdReady = false;
    SD.end();
    enterError("audio file cannot be opened");
    return;
  }

  if (!parseWav(audioFile, audioDataStart, audioDataSize) ||
      !audioFile.seek(audioDataStart)) {
    enterError("audio file is not a supported WAV");
    return;
  }

  audioBytesPlayed = 0;
  audioPlaying = true;
  errorActive = false;
  Serial.printf("Mode %u: %s, file %s\n", currentMode + 1,
                kModes[currentMode].name, kModes[currentMode].fileName);
}

bool rewindAudio() {
  if (!audioFile.seek(audioDataStart)) {
    enterError("audio loop seek failed");
    return false;
  }
  audioBytesPlayed = 0;
  return true;
}

void serviceAudio() {
  if (!audioPlaying) {
    return;
  }

  if (audioBytesPlayed >= audioDataSize && !rewindAudio()) {
    return;
  }

  const uint32_t bytesRemaining = audioDataSize - audioBytesPlayed;
  const size_t bytesRequested =
      min(static_cast<size_t>(bytesRemaining), sizeof(monoBuffer));
  const size_t bytesRead = audioFile.read(
      reinterpret_cast<uint8_t *>(monoBuffer), bytesRequested);

  if (bytesRead != bytesRequested || (bytesRead % sizeof(int16_t)) != 0) {
    enterError("audio data read failed");
    return;
  }

  const size_t sampleCount = bytesRead / sizeof(int16_t);
  for (size_t index = 0; index < sampleCount; ++index) {
    const int16_t sample = static_cast<int16_t>(
        static_cast<int32_t>(monoBuffer[index]) * Audio::kVolumePercent / 100);
    stereoBuffer[index * 2] = sample;
    stereoBuffer[index * 2 + 1] = sample;
  }

  const size_t outputBytes = sampleCount * 2 * sizeof(int16_t);
  size_t bytesWritten = 0;
  const esp_err_t result = i2s_write(
      Audio::kPort, stereoBuffer, outputBytes, &bytesWritten,
      pdMS_TO_TICKS(100));
  if (result != ESP_OK || bytesWritten != outputBytes) {
    enterError("I2S audio write failed");
    return;
  }

  audioBytesPlayed += bytesRead;
}

void serviceErrorLed() {
  if (!errorActive || millis() - errorBlinkAt < 250) {
    return;
  }

  errorBlinkAt = millis();
  errorLedOn = !errorLedOn;
  setRgb(errorLedOn ? 255 : 0, 0, 0);
}

void serviceButton() {
  const bool reading = digitalRead(Pins::kButton);
  if (reading != lastButtonReading) {
    lastButtonReading = reading;
    buttonChangedAt = millis();
  }

  if (reading == stableButtonState || millis() - buttonChangedAt < 40) {
    return;
  }

  stableButtonState = reading;
  if (stableButtonState == LOW) {
    startMode((currentMode + 1) % kModeCount);
  }
}

void setup() {
  Serial.begin(115200);

  rgb.begin();
  rgb.setBrightness(80);
  rgb.clear();
  rgb.show();

  pinMode(Pins::kButton, INPUT_PULLUP);
  lastButtonReading = digitalRead(Pins::kButton);
  stableButtonState = lastButtonReading;

  SPI.begin(Pins::kSdSck, Pins::kSdMiso, Pins::kSdMosi, Pins::kSdCs);
  i2sReady = beginI2s();
  startMode(0);
}

void loop() {
  serviceButton();
  serviceErrorLed();
  serviceAudio();
}
