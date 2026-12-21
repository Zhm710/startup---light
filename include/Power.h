#pragma once
#include "ProductConfig.h"

class Dwell {
    uint32_t since = 0;
    bool tracking = false;
public:
    bool met(bool condition, uint32_t now, uint32_t duration) {
        if (!tracking) since = now;
        tracking = condition;
        return condition && now-since >= duration;
    }
};

class Power {
    cfg::Limits limits;
    Dwell low, depleted, recovered, nearFull;
    uint32_t last = 0;
    bool dimming = false, initialized = false;
    int64_t fade = 0;
public:
    bool usb = false, full = false, blocked = false, invalid = false;
    int mv = 0, filtered = 0, scale = 1000;
    explicit Power(cfg::Limits profile = cfg::batteryLimits) : limits(profile) {}
    bool canRun() const { return initialized && !blocked && !invalid; }
    bool canStart() const { return canRun() && (usb || mv > limits.stopMv); }
    bool white(uint32_t now) const { return usb && !invalid && (full || (now/500)%2 == 0); }

    void update(uint32_t now, int batteryMv, bool plugged) {
        const bool unplugged = usb && !plugged;
        usb = plugged;
        mv = batteryMv;
        invalid = mv <= 0 || mv > cfg::maxReadingMv || !cfg::validProfile(limits);
        if (invalid) {
            initialized = full = false;
            blocked = dimming = true;
            scale = filtered = 0;
            fade = limits.fadeMs;
            low = depleted = recovered = nearFull = Dwell{};
            return;
        }
        uint32_t dt = initialized && !unplugged ? now-last : 0;
        last = now;
        // Round toward the new reading so we can settle exactly at a threshold.
        filtered = initialized && !unplugged ? (filtered*7 + mv + (mv > filtered ? 7 : 0))/8 : mv;
        initialized = true;
        if (!usb) full = false;
        if (nearFull.met(usb && filtered >= limits.fullMv, now, limits.fullMs)) full = true;
        // External power removes battery-only load limits. Charging stays in hardware.
        if (usb) {
            blocked = dimming = false;
            fade = 0;
            scale = 1000;
            low = depleted = recovered = Dwell{};
            return;
        }
        if (low.met(filtered <= limits.dimMv, now, limits.dimMs)) dimming = true;
        // Cutoff is independent of the slow filter and the fade timer.
        if (depleted.met(mv <= limits.stopMv, now, limits.stopMs)) {
            blocked = dimming = true;
            full = false;
            fade = limits.fadeMs;
        }
        // A load-off voltage rebound alone must not restart a stopped motor.
        if (recovered.met(dimming && !blocked && mv >= limits.resumeMv &&
                          filtered >= limits.resumeMv, now, limits.resumeMs)) {
            dimming = false;
        }
        fade += dimming ? int64_t(dt) : -int64_t(dt);
        if (fade < 0) fade = 0;
        if (fade > limits.fadeMs) fade = limits.fadeMs;
        scale = blocked ? 0 : 1000 - int(900*fade/limits.fadeMs);
    }
};
