#include <Arduino.h>
#include <Adafruit_NeoPixel.h>
#include <SD.h>
#include <SPI.h>
#include <cstring>
#include <driver/i2s.h>

// Pin map
constexpr uint8_t RGB_PIN = 48, BUTTON_PIN = 4;
constexpr uint8_t I2S_BCLK = 5, I2S_LRC = 6, I2S_DATA = 7;
constexpr uint8_t SD_CS = 10, SD_MOSI = 11, SD_SCK = 12, SD_MISO = 13;

constexpr uint32_t SAMPLE_RATE = 32000;
constexpr int32_t VOLUME_PERCENT = 25;
constexpr size_t BLOCK_SAMPLES = 256;
constexpr i2s_port_t I2S_PORT = I2S_NUM_0;

struct Mode {
  uint8_t red, green, blue;
  const char *fileName;
};

constexpr Mode MODES[] = {
    {255, 90, 20, "/01_fire.wav"},
    {0, 90, 255, "/02_rain.wav"},
    {0, 190, 70, "/03_forest.wav"},
    {155, 35, 255, "/04_white.wav"},
};
constexpr uint8_t MODE_COUNT = sizeof(MODES) / sizeof(MODES[0]);

// Minimal RIFF/WAV structures. ESP32 is little-endian.
struct RiffHeader {
  char riff[4];
  uint32_t size;
  char wave[4];
} __attribute__((packed));

struct ChunkHeader {
  char id[4];
  uint32_t size;
} __attribute__((packed));

struct PcmFormat {
  uint16_t format, channels;
  uint32_t sampleRate, byteRate;
  uint16_t blockAlign, bitsPerSample;
} __attribute__((packed));

Adafruit_NeoPixel rgb(1, RGB_PIN, NEO_GRB + NEO_KHZ800);
File audioFile;
int16_t monoBuffer[BLOCK_SAMPLES];
int16_t stereoBuffer[BLOCK_SAMPLES * 2];

uint8_t currentMode = 0;
uint32_t dataStart = 0;
uint32_t dataSize = 0;
uint32_t dataPlayed = 0;
bool i2sReady = false;
bool sdReady = false;
bool playing = false;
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
  playing = false;
  if (audioFile) audioFile.close();
  if (i2sReady) i2s_zero_dma_buffer(I2S_PORT);
}

void showError(const char *message) {
  stopAudio();
  errorActive = true;
  errorLedOn = true;
  errorChangedAt = millis();
  setLed(255, 0, 0);
  Serial.printf("ERROR: %s\n", message);
}

template <typename T>
bool readStruct(File &file, T &value) {
  return file.read(reinterpret_cast<uint8_t *>(&value), sizeof(value)) ==
         sizeof(value);
}

bool openWav(File &file) {
  RiffHeader riff;
  if (!readStruct(file, riff) || std::memcmp(riff.riff, "RIFF", 4) != 0 ||
      std::memcmp(riff.wave, "WAVE", 4) != 0) {
    return false;
  }

  bool formatOk = false;
  const uint32_t fileSize = file.size();
  while (file.position() + sizeof(ChunkHeader) <= fileSize) {
    ChunkHeader chunk;
    if (!readStruct(file, chunk)) return false;

    const uint32_t chunkStart = file.position();
    const uint64_t nextChunk = static_cast<uint64_t>(chunkStart) +
                               chunk.size + (chunk.size & 1U);
    if (nextChunk > fileSize) return false;

    if (std::memcmp(chunk.id, "fmt ", 4) == 0) {
      PcmFormat pcm;
      if (chunk.size < sizeof(pcm) || !readStruct(file, pcm)) return false;
      formatOk = pcm.format == 1 && pcm.channels == 1 &&
                 pcm.sampleRate == SAMPLE_RATE && pcm.bitsPerSample == 16 &&
                 pcm.blockAlign == 2 && pcm.byteRate == SAMPLE_RATE * 2;
      if (!formatOk) return false;
    } else if (std::memcmp(chunk.id, "data", 4) == 0 && formatOk) {
      if (chunk.size < 2 || (chunk.size & 1U)) return false;
      dataStart = chunkStart;
      dataSize = chunk.size;
      return true;
    }

    if (!file.seek(static_cast<uint32_t>(nextChunk))) return false;
  }
  return false;
}

bool startI2s() {
  i2s_config_t config = {};
  config.mode = static_cast<i2s_mode_t>(I2S_MODE_MASTER | I2S_MODE_TX);
  config.sample_rate = SAMPLE_RATE;
  config.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
  config.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;
  config.communication_format = I2S_COMM_FORMAT_STAND_I2S;
  config.intr_alloc_flags = ESP_INTR_FLAG_LEVEL1;
  config.dma_buf_count = 8;
  config.dma_buf_len = BLOCK_SAMPLES;
  config.tx_desc_auto_clear = true;

  if (i2s_driver_install(I2S_PORT, &config, 0, nullptr) != ESP_OK) return false;

  i2s_pin_config_t pins = {};
  pins.mck_io_num = I2S_PIN_NO_CHANGE;
  pins.bck_io_num = I2S_BCLK;
  pins.ws_io_num = I2S_LRC;
  pins.data_out_num = I2S_DATA;
  pins.data_in_num = I2S_PIN_NO_CHANGE;
  if (i2s_set_pin(I2S_PORT, &pins) == ESP_OK) return true;

  i2s_driver_uninstall(I2S_PORT);
  return false;
}

void startMode(uint8_t index) {
  stopAudio();
  currentMode = index;
  const Mode &mode = MODES[currentMode];
  setLed(mode.red, mode.green, mode.blue);

  if (!i2sReady || !sdReady) {
    showError("I2S or SD initialization failed");
    return;
  }

  audioFile = SD.open(mode.fileName, FILE_READ);
  if (!audioFile || !openWav(audioFile)) {
    showError("missing or invalid WAV file");
    return;
  }

  dataPlayed = 0;
  playing = true;
  errorActive = false;
  Serial.printf("Mode %u: %s\n", currentMode + 1, mode.fileName);
}

void streamAudio() {
  if (!playing) return;

  if (dataPlayed >= dataSize) {
    if (!audioFile.seek(dataStart)) {
      showError("audio loop failed");
      return;
    }
    dataPlayed = 0;
  }

  const uint32_t remaining = dataSize - dataPlayed;
  const size_t bytes = remaining < sizeof(monoBuffer)
                           ? remaining
                           : sizeof(monoBuffer);
  if (audioFile.read(reinterpret_cast<uint8_t *>(monoBuffer), bytes) != bytes) {
    showError("SD read failed");
    return;
  }

  const size_t samples = bytes / sizeof(int16_t);
  for (size_t i = 0; i < samples; ++i) {
    const int16_t sample = static_cast<int16_t>(
        static_cast<int32_t>(monoBuffer[i]) * VOLUME_PERCENT / 100);
    stereoBuffer[i * 2] = sample;
    stereoBuffer[i * 2 + 1] = sample;
  }

  const size_t outputBytes = samples * 2 * sizeof(int16_t);
  size_t written = 0;
  if (i2s_write(I2S_PORT, stereoBuffer, outputBytes, &written,
                pdMS_TO_TICKS(100)) != ESP_OK ||
      written != outputBytes) {
    showError("I2S write failed");
    return;
  }
  dataPlayed += bytes;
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
  rgb.clear();
  rgb.show();

  pinMode(BUTTON_PIN, INPUT_PULLUP);
  lastButtonRead = stableButton = digitalRead(BUTTON_PIN);

  SPI.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);
  i2sReady = startI2s();
  sdReady = SD.begin(SD_CS, SPI, 4000000) && SD.cardType() != CARD_NONE;
  startMode(0);
}

void loop() {
  updateButton();
  blinkError();
  streamAudio();
}
