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
    bool usb = false, full = false, blocked = false;
    int mv = 0, filtered = 0, scale = 1000;
    explicit Power(cfg::Limits profile = cfg::batteryLimits) : limits(profile) {}
    bool calibrated() const { return cfg::calibrated(limits); }
    bool white(uint32_t now) const { return usb && (full || (now/500)%2 == 0); }

    void update(uint32_t now, int batteryMv, bool plugged) {
        usb = plugged;
        mv = batteryMv;
        uint32_t dt = initialized ? now-last : 0;
        last = now;
        // Round toward the new reading so we can settle exactly at a threshold.
        filtered = initialized ? (filtered*7 + mv + (mv > filtered ? 7 : 0))/8 : mv;
        initialized = true;
        if (!calibrated()) return;
        if (!usb) full = false;
        if (nearFull.met(usb && filtered >= limits.fullMv, now, limits.fullMs)) full = true;
        if (low.met(filtered <= limits.dimMv, now, limits.dimMs)) dimming = true;
        // Cutoff is independent of the slow filter and the fade timer.
        if (mv <= 0 || depleted.met(mv <= limits.stopMv, now, limits.stopMs)) {
            blocked = dimming = true;
            fade = limits.fadeMs;
        }
        // A load-off voltage rebound alone must not restart a stopped motor.
        if (recovered.met(dimming && mv >= limits.resumeMv && filtered >= limits.resumeMv &&
                          (!blocked || usb), now, limits.resumeMs)) {
            if (blocked) fade = 0; // Controls handles the 1 s restart ramp
            blocked = dimming = false;
        }
        fade += dimming ? int64_t(dt) : -int64_t(dt);
        if (fade < 0) fade = 0;
        if (fade > limits.fadeMs) fade = limits.fadeMs;
        scale = blocked ? 0 : 1000 - int(900*fade/limits.fadeMs);
    }
};
