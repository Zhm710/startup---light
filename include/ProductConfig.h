#pragma once
#include <stdint.h>

namespace cfg {
// Gen 1, ESP32-S3-WROOM-1-N16R8. Logical I2S channels, no software swap.
constexpr uint8_t touch = 1, powerMode = 2, amp = 4, bclk = 5, ws = 6, data = 7;
constexpr uint8_t motor = 8, battery = 9, usbN = 10, white = 11;
constexpr uint8_t rgb[] = {17, 18, 21};
constexpr uint32_t baud = 115200;
struct Mode { const char *file; uint8_t color[3]; };
constexpr Mode modes[] = {
    {"/cloud.mp3",    {255, 85, 0}},
    {"/lake.mp3",     {0, 0, 255}},
    {"/meadow.mp3",   {0, 255, 0}},
    {"/stillbay.mp3", {155, 0, 255}}
};
constexpr uint8_t count = sizeof(modes) / sizeof(Mode);
constexpr uint32_t holdMs = 1000, doubleMs = 300, travelMs = 3000;
constexpr uint32_t fadeMs = 1000, saveDelayMs = 3000;
constexpr int minimum = 100, maximum = 1000; // parts per thousand

// Gen1 first-board trial. These settings are not measured limits or cell protection.
constexpr uint32_t sampleMs = 10, debounceMs = 40, baselineSamples = 100;
constexpr uint32_t pressPercent = 25, releasePercent = 12;
constexpr uint32_t pwmHz = 5000, pwmBits = 12, ledCap = 410; // out of 4095
constexpr int gainQ15 = 2048; // digital amplitude, not watts
constexpr bool motorEnabled = true; // GPIO8 command only. No current or RPM feedback.
constexpr uint32_t adcPeriodMs = 100, dividerTopK = 220, dividerBottomK = 100;
constexpr int adcOffsetMv = 0, adcScalePermille = 1000;
struct Limits {
    int stopMv, dimMv, resumeMv, fullMv;
    uint32_t stopMs, dimMs, resumeMs, fullMs, fadeMs;
};
// Provisional loaded pack readings (mV) and dwell times (ms). Calibrate on the board.
constexpr Limits batteryLimits = {
    3300, 3450, 3650, 4150,     // stop, dim, battery-only fade recovery, near-full
    1000, 10000, 10000, 60000, // respective dwell times
    30000                      // sound and light fade time
};
constexpr int maxReadingMv = 4350; // Reject implausible ADC readings, not charge control.
constexpr bool validProfile(Limits v) {
    return v.stopMv > 0 && v.stopMv < v.dimMv && v.dimMv < v.resumeMv &&
           v.resumeMv < v.fullMv && v.fullMv < maxReadingMv &&
           v.stopMs && v.dimMs && v.resumeMs && v.fullMs && v.fadeMs;
}
static_assert(validProfile(batteryLimits), "Incomplete battery profile");
static_assert(gainQ15 > 0 && gainQ15 <= 32768 && ledCap < (1u<<pwmBits), "Check output caps");
constexpr uint32_t factoryTimeoutMs = 60000, lightTestMs = 3000, toneMs = 1200;
constexpr uint32_t motorTestMs = 300, modeTestMs = 8000;
}
