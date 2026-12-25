#ifdef __MONO_MOD__
#include "service.h"
#include "codec.h"

namespace DspControl {
volatile Diagnostics diagnostics;
static volatile uint8_t master, expression = 127;
static uint8_t sentMaster, sentExpression;

uint8_t start()
{
    master = 127;
    expression = 127;
    return master;
}

void requestMaster(uint8_t value) { if (value <= 127) master = value; }
void requestExpression(uint8_t value) { if (value <= 127) expression = value; }

enum class Phase { Offline, Qualify, Apply, Codec, Ready, Backoff };
static Phase phase;
static uint32_t since, lastLoad, lastMeter, lastFaults;
static uint8_t lastTap = TAP_COUNT;
static uint16_t lastEpoch;

static void disconnect()
{
    CODEC_Service(false);
    diagnostics.online = false;
    phase = Phase::Offline;
    lastTap = TAP_COUNT;
}

static bool failed(uint32_t now)
{
    disconnect();
    ++diagnostics.errors;
    phase = Phase::Backoff;
    since = now;
    return false;
}

bool service(bool ready, uint32_t now, uint8_t tap, DspMaster::Levels& levels)
{
    if (!ready) {
        disconnect();
        return false;
    }
    if (phase == Phase::Backoff && now - since < 50u) return false;
    if (phase == Phase::Offline || phase == Phase::Backoff) {
        phase = Phase::Qualify;
        since = now;
        return false;
    }
    if (phase == Phase::Qualify) {
        if (now - since < 6u) return false;
        if (!DspMaster::probe()) return failed(now);
        phase = Phase::Apply;
        return false;
    }
    if (phase == Phase::Apply) {
        sentMaster = master;
        sentExpression = expression;
        if (!DspMaster::setVolume(sentMaster, sentExpression)) return failed(now);
        diagnostics.level = sentMaster;
        diagnostics.expression = sentExpression;
        phase = Phase::Codec;
        return false;
    }
    // Never release PDN on a low pin alone. If controls moved during startup,
    // send the new pair before enabling the converters.
    if (phase == Phase::Codec && (master != sentMaster || expression != sentExpression)) {
        CODEC_Service(false);
        phase = Phase::Apply;
        return false;
    }
    if (!CODEC_Service(true)) return false;
    if (phase == Phase::Codec) {
        phase = Phase::Ready;
        ++diagnostics.sessions;
        lastLoad = now - 170u;
        lastFaults = now - 1000u;
        return false;
    }
    const uint8_t a = master, b = expression;
    const bool setA = a != diagnostics.level;
    const bool setB = b != diagnostics.expression;
    if (setA || setB) {
        const bool ok = setA && setB ? DspMaster::setVolume(a, b) :
            DspMaster::setControl(setA ? WIRE_LEVEL : WIRE_EXPRESSION, setA ? a : b);
        if (!ok) return failed(now);
        diagnostics.level = a;
        diagnostics.expression = b;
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
        diagnostics.online = true;
        lastLoad = now;
        return false;
    }
    if (now - lastFaults >= 1000u) {
        uint32_t faults[8];
        if (!DspMaster::readFaults(faults)) return failed(now);
        for (unsigned i = 0; i < 8; ++i) diagnostics.faults[i] = faults[i];
        lastFaults = now;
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
