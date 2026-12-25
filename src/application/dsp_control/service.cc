#if DSP_SPI_CONTROL
#include "service.h"

namespace DspControl {
volatile Diagnostics diagnostics;
static volatile uint8_t master = 0xff, expression = 0xff;
void requestMaster(uint8_t value) { if (value <= 127) master = value; }
void requestExpression(uint8_t value) { if (value <= 127) expression = value; }

enum class Phase { Offline, Probe, Budget, Readback, Ready, Backoff };
static Phase phase;
static uint32_t lastError, lastLoad, lastMeter, lastSync;
static uint8_t lastTap = TAP_COUNT;
static uint16_t lastEpoch;

static bool failed(uint32_t now)
{
    ++diagnostics.errors;
    diagnostics.online = false;
    phase = Phase::Backoff;
    lastError = now;
    return false;
}

bool service(bool codecRunning, uint32_t now, uint8_t tap, DspMaster::Levels& levels)
{
    if (!codecRunning) {
        phase = Phase::Offline;
        diagnostics.online = false;
        return false;
    }
    if (phase == Phase::Backoff && now - lastError < 50u) return false;
    if (phase == Phase::Offline || phase == Phase::Backoff) {
        phase = Phase::Probe;
        lastTap = TAP_COUNT;
        lastLoad = now - 170u;
    }
    if (phase == Phase::Probe) {
        if (!DspMaster::probe()) return failed(now);
        phase = Phase::Budget;
        return false;
    }
    if (phase == Phase::Budget) {
        uint32_t cycles;
        if (!DspMaster::readBudget(cycles)) return failed(now);
        diagnostics.budget = cycles;
        phase = Phase::Readback;
        return false;
    }
    if (phase == Phase::Readback || now - lastSync >= 1000u) {
        uint8_t a, b;
        if (!DspMaster::readVolume(a, b)) return failed(now);
        diagnostics.level = a;
        diagnostics.expression = b;
        diagnostics.online = true;
        lastSync = now;
        phase = Phase::Ready;
        return false;
    }
    const uint8_t a = master, b = expression;
    const bool setA = a <= 127 && a != diagnostics.level;
    const bool setB = b <= 127 && b != diagnostics.expression;
    if (setA || setB) {
        const bool ok = setA && setB ? DspMaster::setVolume(a, b) :
            DspMaster::setControl(setA ? WIRE_LEVEL : WIRE_EXPRESSION, setA ? a : b);
        if (!ok) return failed(now);
        if (setA) diagnostics.level = a;
        if (setB) diagnostics.expression = b;
        return false;
    }
    if (now - lastLoad >= 170u) {
        DspMaster::Performance perf;
        if (!DspMaster::readLoad(perf)) return failed(now);
        diagnostics.budget = perf.budget;
        diagnostics.windows = perf.windows;
        diagnostics.average = perf.average;
        diagnostics.peak = perf.peak;
        diagnostics.blocks = perf.blocks;
        lastLoad = now;
        return false;
    }
    if (tap >= TAP_COUNT) {
        lastTap = TAP_COUNT;
        return false;
    }
    if (tap == lastTap && now - lastMeter < 40u) return false;
    if (!DspMaster::readLevels(tap, levels)) return failed(now);
    lastMeter = now;
    const bool changed = tap != lastTap || levels.epoch != lastEpoch;
    lastTap = tap;
    lastEpoch = levels.epoch;
    return changed && (levels.flags & TAP_VALID);
}
}
#endif
