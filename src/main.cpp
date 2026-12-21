#include <Arduino.h>
#include <LittleFS.h>
#include <Preferences.h>
#include "Controls.h"
#include "Power.h"
#include "Factory.h"
#include "Motor.h"
#include "Playback.h"

namespace {
Controls device;
Touch pad;
Power power;
Factory fixture;
Playback audio;
Preferences prefs;
bool nvsReady, mounted, fault, pwmReady;
uint32_t saved, changedAt, lastTouch, lastAdc;
int pinMv;

void readPower(uint32_t now) {
    lastAdc = now;
    pinMv = analogReadMilliVolts(cfg::battery);
    int mv = int(int64_t(pinMv)*(cfg::dividerTopK+cfg::dividerBottomK)*cfg::adcScalePermille
                 /cfg::dividerBottomK/1000) + cfg::adcOffsetMv;
    power.update(now, mv, digitalRead(cfg::usbN) == LOW);
    if (power.blocked) digitalWrite(cfg::motor, LOW);
}

void save(uint32_t now, bool force) {
    uint32_t word = device.settings.encode();
    if (!nvsReady || saved == word || device.holding()) return;
    if (!force && now-changedAt < cfg::saveDelayMs) return;
    changedAt = now;
    if (prefs.putUInt("state",word) == sizeof(word)) saved = word;
    else Serial.println("ERR NVS save");
}

void info() {
    Serial.printf("GEN1 sample2 flash=%u psram=%u fs=%d nvs=%d pwm=%d battery_profile=trial motor_enabled=%d\n",
                  ESP.getFlashChipSize(), ESP.getPsramSize(), mounted, nvsReady, pwmReady,
                  cfg::motorEnabled);
    if (!mounted) return;
    for (auto &m : cfg::modes) {
        File f = LittleFS.open(m.file,"r");
        Serial.printf("%s bytes=%u\n",m.file,f ? unsigned(f.size()) : 0u);
    }
}

void processLine(const char *line, uint32_t now) {
    bool idle = device.idle() && !pad.down;
    Reply result = fixture.command(line,now,idle,!power.canStart());
    switch (result) {
        case Reply::Ignored: break;
        case Reply::Busy: Serial.println("ERR busy or power unavailable"); break;
        case Reply::Entered:
            fault = false;
            Serial.println("FACTORY ready");
            break;
        case Reply::Info: info(); break;
        case Reply::Read:
            Serial.printf("raw=%u base=%u ready=%d touch=%d adc_mV=%d est_mV=%d filtered_mV=%d usb=%d full_est=%d track=%d samples=%u blocked=%d invalid=%d scale=%d motor_pin=%d\n",
                          pad.raw, pad.base, pad.ready(), pad.down, pinMv, power.mv,
                          power.filtered, power.usb, power.full, audio.current, audio.samples(),
                          power.blocked, power.invalid, power.scale, digitalRead(cfg::motor));
            break;
        case Reply::Started: Serial.printf("COMMAND %s\n", line); break;
        case Reply::Stopped: Serial.println("OFF"); break;
        case Reply::Locked: Serial.println("LOCKED motor"); break;
        case Reply::Bad: Serial.println("ERR command, outputs off"); break;
        case Reply::Exit: Serial.println("FACTORY exit"); break;
    }
}

void pollConsole(uint32_t now) {
    static char line[40];
    static size_t len = 0;
    static bool bad = false;
    for (int n=0; n<40 && Serial.available(); ++n) {
        int ch = Serial.read();
        if (ch=='\n' || ch=='\r') {
            if (len || bad) {
                line[len] = 0;
                processLine(bad ? "INVALID" : line, now);
                bad = false;
                len = 0;
                return;
            }
        } else if (ch<32 || ch>126 || len+1>=sizeof(line)) bad = true;
        else line[len++] = char(ch);
    }
}

void lamp(const Scene &s) {
    for (int i=0; i<3; ++i) {
        uint32_t duty = uint64_t(s.rgb[i])*power.scale*cfg::ledCap/1000000;
        ledcWrite(i, duty);
    }
}

void drive(uint32_t now) {
    Scene s = device.scene;
    const bool motor = motorOutput(device,fixture,power);
    bool white = power.white(now);
    int track = (device.active() || device.phase == Phase::Closing) ? s.song : Playback::silent;
    if (fixture.enabled) {
        s = Scene{};
        white = false;
        track = Playback::silent;
        switch (fixture.test) {
            case Test::Red: s.rgb[0]=1000; break;
            case Test::Green: s.rgb[1]=1000; break;
            case Test::Blue: s.rgb[2]=1000; break;
            case Test::White: white = true; break;
            case Test::Left: track = Playback::left; s.volume=500; break;
            case Test::Right: track = Playback::right; s.volume=500; break;
            case Test::Motor: break;
            case Test::Mode:
                track = fixture.mode;
                for (int i=0; i<3; ++i) s.rgb[i]=cfg::modes[track].color[i]*500/255;
                s.volume=500;
                break;
            case Test::Off: break;
        }
    } else if (fault && device.phase == Phase::Standby && !power.blocked) {
        s.rgb[0] = now%1000 < 150 ? 250 : 0;
    }
    bool running = track != Playback::silent || motor || fixture.test != Test::Off;
    digitalWrite(cfg::powerMode, running);
    digitalWrite(cfg::white, white);
    if (!motor) digitalWrite(cfg::motor, LOW);
    if (!audio.play(track, s.volume*power.scale/1000, now, mounted) || (!pwmReady && running)) {
        digitalWrite(cfg::motor, LOW);
        audio.stop();
        lamp(Scene{});
        digitalWrite(cfg::powerMode, LOW);
        fixture.exit();
        device.abort(pad.down);
        fault = true;
        Serial.printf("ERR playback or PWM track=%d, standby\n",track);
        return;
    }
    if (motor) digitalWrite(cfg::motor, HIGH);
    lamp(s);
}
} // namespace

void setup() {
    for (uint8_t pin : {cfg::motor, cfg::amp, cfg::white, cfg::powerMode}) {
        pinMode(pin, OUTPUT);
        digitalWrite(pin, LOW);
    }
    pwmReady = true;
    for (int i=0; i<3; ++i) {
        if (!ledcSetup(i,cfg::pwmHz,cfg::pwmBits)) pwmReady = false;
        ledcWrite(i,0);
        ledcAttachPin(cfg::rgb[i],i);
    }
    pinMode(cfg::usbN, INPUT);
    analogSetPinAttenuation(cfg::battery,ADC_11db);
    Serial.begin(cfg::baud);
    nvsReady = prefs.begin("light-gen1",false);
    if (nvsReady) device.settings.restore(prefs.getUInt("state",0));
    saved = device.settings.encode();
    mounted = LittleFS.begin(false, "/littlefs", 5, "littlefs");
    readPower(millis());
    info();
    Serial.println("STANDBY");
}

void loop() {
    uint32_t now = millis();
    if (now-lastAdc >= cfg::adcPeriodMs) readPower(now);
    if (now-lastTouch >= cfg::sampleMs) {
        lastTouch = now;
        pad.sample(now,touchRead(cfg::touch));
        if (!pad.ready()) device.cancelTouch(false);
    }
    bool testing = fixture.enabled;
    if (fixture.tick(now,!power.canStart())) {
        digitalWrite(cfg::motor, LOW);
        Serial.println(fixture.enabled ? "TEST done" : "FACTORY exit");
    }
    pollConsole(now);
    bool stoppedLow = false;
    if (testing || fixture.enabled) {
        device.cancelTouch(pad.down);
    } else {
        auto previous = device.phase;
        uint32_t value = device.settings.encode();
        // Invalid sensing cancels automatic restart. Low voltage alone retains the scene.
        if (power.invalid) device.abort(pad.down);
        const bool inhibit = power.blocked || (device.phase == Phase::Standby && !power.canStart());
        device.tick(now,pad.down,inhibit);
        if (device.active()) fault = false;
        if (device.settings.encode() != value || device.holding()) changedAt = now;
        bool stopping = previous != device.phase &&
                        (device.phase == Phase::Closing || device.phase == Phase::Low);
        stoppedLow = device.phase == Phase::Low && stopping;
        if (stopping) digitalWrite(cfg::motor, LOW);
        if (!stoppedLow) save(now,stopping);
    }
    drive(now);
    if (stoppedLow) save(now,true);
    delay(audio.current == Playback::silent ? 5 : 1);
}
