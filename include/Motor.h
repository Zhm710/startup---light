#pragma once
#include "Controls.h"
#include "Factory.h"
#include "Power.h"

// Only the explicit pulse test may move the motor while the fixture owns the outputs.
inline bool motorOutput(const Controls &device, const Factory &fixture, const Power &power) {
    if (!cfg::motorEnabled || !power.canRun()) return false;
    if (fixture.enabled) return fixture.test == Test::Motor && power.canStart();
    return device.active();
}
