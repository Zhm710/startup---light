#pragma once
#include "ProductConfig.h"
#include <string.h>

enum class Test { Off, Red, Green, Blue, White, Left, Right, Motor, Mode };
enum class Reply { Ignored, Busy, Entered, Exit, Bad, Locked, Info, Read, Started, Stopped };

class Factory {
    uint32_t last = 0, started = 0, duration = 0;
public:
    bool enabled = false;
    Test test = Test::Off;
    uint8_t mode = 0;
    void exit() { enabled = false; test = Test::Off; }
    bool tick(uint32_t now, bool blocked) {
        if (!enabled) return false;
        if (blocked || now-last >= cfg::factoryTimeoutMs) { exit(); return true; }
        if (test != Test::Off && now-started >= duration) { test = Test::Off; return true; }
        return false;
    }
    Reply command(const char *line, uint32_t now, bool idle, bool blocked) {
        // Keep diagnostics accessible even if no usable pack voltage is present.
        if (!enabled && !strcmp(line,"BATTERY_READ")) return Reply::Read;
        if (!enabled) {
            if (strcmp(line,"FACTORY ENTER")) return Reply::Ignored;
            if (!idle || blocked) return Reply::Busy;
            enabled = true;
            last = now;
            return Reply::Entered;
        }
        last = now;
        if (blocked || !strcmp(line,"EXIT")) { exit(); return Reply::Exit; }
        if (!strcmp(line,"INFO") || !strcmp(line,"SELF_TEST")) return Reply::Info;
        if (!strcmp(line,"TOUCH_READ") || !strcmp(line,"USB_STATUS") ||
            !strcmp(line,"BATTERY_READ")) return Reply::Read;
        if (test==Test::Motor && !strcmp(line,"MOTOR_TEST")) return Reply::Busy;
        test = Test::Off;
        if (!strcmp(line,"OFF")) return Reply::Stopped;
        started = now;
        duration = cfg::lightTestMs;
        if (!strcmp(line,"LED_RED")) test = Test::Red;
        else if (!strcmp(line,"LED_GREEN")) test = Test::Green;
        else if (!strcmp(line,"LED_BLUE")) test = Test::Blue;
        else if (!strcmp(line,"CHARGE_LED")) test = Test::White;
        else if (!strcmp(line,"AUDIO_LEFT") || !strcmp(line,"AUDIO_RIGHT")) {
            test = line[6]=='L' ? Test::Left : Test::Right;
            duration = cfg::toneMs;
        } else if (!strcmp(line,"MOTOR_TEST")) {
            if (!cfg::motorEnabled) return Reply::Locked;
            test = Test::Motor;
            duration = cfg::motorTestMs;
        } else if (!strncmp(line,"MODE_",5) && line[5]>='1' && line[5]<'1'+cfg::count && !line[6]) {
            mode = line[5]-'1';
            test = Test::Mode;
            duration = cfg::modeTestMs;
        } else return Reply::Bad;
        return Reply::Started;
    }
};
