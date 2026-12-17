#pragma once
#include <Arduino.h>
#include <AudioFileSourceLittleFS.h>
#include <AudioGeneratorMP3.h>
#include <driver/i2s.h>
#include "ProductConfig.h"

// All four assets and both fixture tones use exactly the same physical bus.
class StereoOut : public AudioOutput {
    static constexpr i2s_port_t port = I2S_NUM_0;
    uint32_t buffer[64];
    size_t used = 0, sent = 0;
    bool installed = false;
public:
    int gain = 0;
    bool fault = false;
    uint32_t samples = 0;
    bool SetRate(int rate) override { if (rate && rate != 48000) fault = true; return !fault; }
    bool SetChannels(int n) override { if (n && n != 2) fault = true; return !fault; }
    bool begin() override {
        if (installed) return false;
        fault = false;
        samples = used = sent = 0;
        i2s_config_t c = {};
        c.mode = i2s_mode_t(I2S_MODE_MASTER | I2S_MODE_TX);
        c.sample_rate = 48000;
        c.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
        c.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;
        c.communication_format = I2S_COMM_FORMAT_STAND_I2S;
        c.dma_buf_count = 8;
        c.dma_buf_len = 128;
        c.tx_desc_auto_clear = true;
        if (i2s_driver_install(port, &c, 0, nullptr) != ESP_OK) return false;
        installed = true;
        i2s_pin_config_t pins = {};
        pins.mck_io_num = pins.data_in_num = I2S_PIN_NO_CHANGE;
        pins.bck_io_num = cfg::bclk;
        pins.ws_io_num = cfg::ws;
        pins.data_out_num = cfg::data;
        if (i2s_set_pin(port, &pins) != ESP_OK || i2s_zero_dma_buffer(port) != ESP_OK) {
            stop();
            return false;
        }
        return true;
    }
    bool stop() override {
        digitalWrite(cfg::amp, LOW);
        if (installed) i2s_driver_uninstall(port);
        installed = false;
        return true;
    }
    bool ConsumeSample(int16_t s[2]) override {
        if (fault || !installed) return false;
        if (used == 64) {
            size_t done = 0;
            auto *p = reinterpret_cast<uint8_t*>(buffer);
            if (i2s_write(port, p+sent, sizeof(buffer)-sent, &done, 0) != ESP_OK)
                fault = true;
            sent += done;
            if (fault || sent < sizeof(buffer)) return false;
            used = sent = 0;
            if (samples == 64) digitalWrite(cfg::amp, HIGH);
        }
        // The MP3 library pushes its saved sample once before decoding frame zero.
        uint16_t left = samples ? int32_t(s[0])*gain/32768 : 0;
        uint16_t right = samples ? int32_t(s[1])*gain/32768 : 0;
        buffer[used++] = (uint32_t(right)<<16) | left;
        ++samples;
        return true;
    }
};

// libmad can close the stream itself at the last incomplete frame.
class TrackFile : public AudioFileSourceLittleFS {
public:
    bool atEnd = false;
    uint32_t read(void *dst, uint32_t len) override {
        uint32_t n = AudioFileSourceLittleFS::read(dst,len);
        atEnd = getPos() == getSize();
        return n;
    }
};

class Playback {
    StereoOut out;
    TrackFile file;
    alignas(8) uint8_t space[AudioGeneratorMP3::preAllocSize()];
    AudioGeneratorMP3 decoder{space, sizeof(space)};
    uint32_t progressAt = 0;
    bool decoding = false;
    bool start(int track, uint32_t now, bool mounted) {
        stop();
        if (track < cfg::count) {
            file.atEnd = false;
            if (!mounted || !file.open(cfg::modes[track].file) || !decoder.begin(&file, &out)) {
                stop();
                return false;
            }
            decoding = true;
        } else if (!out.begin()) return false;
        current = track;
        progressAt = now;
        return true;
    }
public:
    static constexpr int silent = -1, left = cfg::count, right = left+1;
    int current = silent;
    uint32_t samples() const { return out.samples; }
    void stop() {
        if (decoding) decoder.stop();
        else out.stop();
        if (file.isOpen()) file.close();
        decoding = false;
        current = silent;
    }
    bool play(int track, int volume, uint32_t now, bool mounted) {
        if (track == silent) {
            if (current != silent) stop();
            return true;
        }
        if (track != current && !start(track, now, mounted)) return false;
        out.gain = volume * cfg::gainQ15 / 1000;
        uint32_t before = samples();
        if (decoding) {
            if (!decoder.loop()) {
                // Only retry a usable, fully consumed file. Never spin on a bad asset.
                bool eof = file.atEnd && samples() >= 48000 && !out.fault;
                stop();
                return eof;
            }
        } else {
            for (int i=0; i<1024; ++i) {
                int16_t frame[2] = {};
                frame[track-left] = int16_t(8192*sinf(6.2831853f*(samples()%96)/96));
                if (!out.ConsumeSample(frame)) break;
            }
        }
        if (samples() != before) progressAt = now;
        return !out.fault && now-progressAt < 500;
    }
};
