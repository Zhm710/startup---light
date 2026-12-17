#pragma once
#include "ProductConfig.h"

struct Settings {
    uint8_t mode = 0;
    int level = cfg::maximum;
    bool up = false;

    uint32_t encode() const {
        return 0xA1010000u | (uint32_t(mode) << 11) | (uint32_t(up) << 10) | level;
    }
    bool restore(uint32_t word) {
        int n = word & 1023;
        if ((word & 0xffffe000u) != 0xA1010000u || n < cfg::minimum || n > cfg::maximum)
            return false;
        mode = (word >> 11) & 3;
        level = n;
        up = word & 1024;
        return true;
    }
};

class Touch {
    uint32_t samples = 0, edge = 0;
    bool candidate = false;
public:
    uint32_t raw = 0, base = 0;
    bool down = false;
    bool ready() const { return samples == cfg::baselineSamples; }

    // S3 counts rise on touch. Require a quiet start and track slow drift only at rest.
    void sample(uint32_t now, uint32_t value) {
        raw = value;
        if (!value) { down = candidate = false; samples = base = 0; return; }
        if (!ready()) {
            if (!samples) base = value;
            else base = (uint64_t(base)*samples + value)/(samples+1);
            ++samples;
            return;
        }
        uint32_t percent = candidate ? cfg::releasePercent : cfg::pressPercent;
        bool hit = uint64_t(value)*100 > uint64_t(base)*(100 + percent);
        if (hit != candidate) { edge = now; candidate = hit; }
        if (now-edge >= cfg::debounceMs) down = candidate;
        if (!down && !candidate)
            base = (63ULL*base + value + 32)/64;
    }
};

enum class Phase { Standby, Starting, Playing, Changing, Closing, Low };
struct Scene {
    int rgb[3] = {};
    int volume = 0;
    uint8_t song = 0;
};

class Controls {
    bool pressed = false, pending = false, second = false, held = false, ignore = false;
    uint32_t pressAt = 0, releaseAt = 0, transition = 0;
    int origin = 0;
    Scene from;
    void enter(Phase p, uint32_t now) {
        from = scene;
        if (p == Phase::Starting) scene.song = settings.mode;
        phase = p;
        transition = now;
    }
    void change(uint32_t now) {
        settings.mode = (settings.mode + 1) % cfg::count;
        enter(Phase::Changing, now);
    }
    void ramp(uint32_t elapsed) {
        if (!held) {
            origin = settings.level;
            if (origin == cfg::maximum) settings.up = false;
            if (origin == cfg::minimum) settings.up = true;
            settings.up = !settings.up; // store the NEXT direction
            held = true;
        }
        uint32_t t = elapsed - cfg::holdMs;
        if (t > cfg::travelMs) t = cfg::travelMs;
        int delta = t * (cfg::maximum - cfg::minimum) / cfg::travelMs;
        int value = origin + (settings.up ? -delta : delta);
        settings.level = value < cfg::minimum ? cfg::minimum :
                         value > cfg::maximum ? cfg::maximum : value;
    }
    void render(uint32_t now) {
        if (phase == Phase::Low || phase == Phase::Standby) { scene = Scene{}; return; }
        uint32_t age = now - transition;
        if (age >= cfg::fadeMs && phase == Phase::Closing) {
            phase = Phase::Standby;
            scene = Scene{};
            return;
        }
        if (age >= cfg::fadeMs) phase = Phase::Playing;
        int t = phase == Phase::Playing ? 1000 : int(age*1000/cfg::fadeMs);
        int level = phase == Phase::Closing ? 0 : settings.level;
        for (int i=0; i<3; ++i) {
            int target = cfg::modes[settings.mode].color[i]*level/255;
            scene.rgb[i] = (from.rgb[i]*(1000-t) + target*t)/1000;
        }
        bool cross = phase == Phase::Changing;
        scene.song = (cross && t < 500) || phase == Phase::Closing ? from.song : settings.mode;
        scene.volume = cross ? (t < 500 ? from.volume*(500-t)/500 : level*(t-500)/500)
                             : (from.volume*(1000-t) + level*t)/1000;
    }
public:
    Settings settings;
    Phase phase = Phase::Standby;
    Scene scene;

    bool active() const {
        return phase == Phase::Playing || phase == Phase::Starting || phase == Phase::Changing;
    }
    bool holding() const { return held; }
    bool idle() const { return phase == Phase::Standby && !pressed && !pending; }
    void cancelTouch(bool down) {
        pressed = pending = second = held = false;
        ignore = down;
    }
    void abort(bool down) {
        phase = Phase::Standby;
        scene = Scene{};
        cancelTouch(down);
    }
    void tick(uint32_t now, bool down, bool blocked) {
        render(now);
        if (blocked) {
            if (active()) phase = Phase::Low;
            if (phase == Phase::Closing) phase = Phase::Standby;
            scene = Scene{};
            cancelTouch(down);
            return;
        }
        if (phase == Phase::Low) enter(Phase::Starting, now);
        if (ignore || phase == Phase::Closing) { cancelTouch(down); return; }

        // Window measured from first release to second debounced press, inclusive.
        if (pending && now-releaseAt > cfg::doubleMs) {
            pending = false;
            change(now);
        }
        if (down && !pressed) {
            pressAt = now;
            second = pending;
            pending = false;
            pressed = true;
        }
        if (!pressed) return;
        uint32_t duration = now-pressAt;
        if (duration >= cfg::holdMs && active()) ramp(duration);
        if (down) return;
        pressed = held = false;
        if (duration >= cfg::holdMs) return;
        if (phase == Phase::Standby) enter(Phase::Starting, now);
        else if (second) enter(Phase::Closing, now);
        else { pending = true; releaseAt = now; }
    }
};
