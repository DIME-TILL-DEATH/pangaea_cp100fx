#include "backend.h"
#if CP100FX_DSP3
#include "telemetry.h"
#include "frame.h"

namespace DspControl {
using DspFrame::readU16LE;
using DspFrame::readU32LE;
constexpr uint32_t loadPeriodMs = 170, meterPeriodMs = 40, faultsPeriodMs = 1000;

static bool readWord(uint8_t parameter, uint32_t& result)
{
    uint8_t data[4];
    if (!DspFrame::read(WIRE_SYSTEM, parameter, data, sizeof data)) return false;
    result = readU32LE(data);
    return true;
}

bool probe()
{
    uint32_t id;
    return readWord(WIRE_INFO, id) && id == WIRE_INFO_VALUE;
}

bool readBudget(uint32_t& cycles) { return readWord(WIRE_BUDGET, cycles); }

bool readLoad(Performance& data)
{
    uint8_t body[LOAD_BYTES];
    if (!DspFrame::read(WIRE_SYSTEM, WIRE_LOAD, body, sizeof body)) return false;
    data.sequence = readU32LE(body + LOAD_SEQUENCE);
    data.blocks = readU32LE(body + LOAD_BLOCKS);
    data.budget = readU32LE(body + LOAD_BUDGET);
    data.windows = readU32LE(body + LOAD_WINDOWS);
    data.average = readU32LE(body + LOAD_AVERAGE);
    data.windowPeak = readU32LE(body + LOAD_WINDOW_PEAK);
    data.last = readU32LE(body + LOAD_LAST);
    data.peak = readU32LE(body + LOAD_PEAK);
    return true;
}

bool readFaults(Faults& data)
{
    uint8_t body[FAULT_BYTES];
    if (!DspFrame::read(WIRE_SYSTEM, WIRE_FAULTS, body, sizeof body)) return false;
    data.sequence = readU32LE(body + FAULT_SEQUENCE);
    data.handlerOverBudget = readU32LE(body + FAULT_HANDLER_OVER);
    data.overBudget = readU32LE(body + FAULT_OVER);
    data.lateEntry = readU32LE(body + FAULT_LATE);
    data.repeatedHalf = readU32LE(body + FAULT_HALF);
    data.rxReused = readU32LE(body + FAULT_RX_REUSED);
    data.txActiveAfterPack = readU32LE(body + FAULT_TX_ACTIVE);
    data.mode1Failures = readU32LE(body + FAULT_MODE1);
    return true;
}

bool readMemory(MemoryReport& data)
{
    uint8_t body[MEMORY_BYTES];
    if (!DspFrame::read(WIRE_SYSTEM, WIRE_MEMORY, body, sizeof body)) return false;
    MemoryReport result = {
        readU32LE(body + MEMORY_STATUS), readU32LE(body + MEMORY_TESTED),
        readU32LE(body + MEMORY_AVAILABLE), readU32LE(body + MEMORY_CLOCK),
        readU32LE(body + MEMORY_OFFSET), readU32LE(body + MEMORY_EXPECTED),
        readU32LE(body + MEMORY_OBSERVED), readU32LE(body + MEMORY_SDSTAT)
    };
    if (result.status > CP100FX_SDRAM_DATA_ERROR || result.testedWords > 0x800000u ||
        result.availableWords > result.testedWords ||
        (result.availableWords && !result.fullPass())) return false;
    data = result;
    return true;
}

bool readLevels(uint8_t tap, Levels& data)
{
    uint8_t body[METER_BYTES];
    constexpr uint8_t allowedFlags = TAP_VALID | TAP_CLIP_L | TAP_CLIP_R;
    if (tap >= TAP_COUNT ||
        !DspFrame::read(WIRE_SYSTEM, WIRE_METER_BASE + tap, body, sizeof body) ||
        body[METER_TAP_OFFSET] != tap || (body[METER_FLAGS_OFFSET] & ~allowedFlags)) return false;
    data.tap = tap;
    data.flags = body[METER_FLAGS_OFFSET];
    data.epoch = readU16LE(body + METER_EPOCH_OFFSET);
    data.left = readU16LE(body + METER_LEFT_OFFSET);
    data.right = readU16LE(body + METER_RIGHT_OFFSET);
    return true;
}

void Telemetry::restart(uint32_t now)
{
    invalidateMemory();
    memory = {};
    memoryPending = true;
    lastLoad = now - loadPeriodMs;
    lastFaults = now - faultsPeriodMs;
    lastTap = TAP_COUNT;
}

Poll Telemetry::poll(uint32_t now, uint8_t tap, Levels& levels)
{
    if (now - lastLoad >= loadPeriodMs) {
        if (!readLoad(load)) return Poll::Error;
        lastLoad = now;
        return Poll::Loaded;
    }
    if (now - lastFaults >= faultsPeriodMs) {
        if (!readFaults(faults)) return Poll::Error;
        lastFaults = now;
        return Poll::Idle;
    }
    if (memoryPending) {
        memoryPending = false;
        // Diagnostic extension: absence on older DSP3 must not disable audio.
        if (readMemory(memory)) memoryStatus = int(memory.status);
        return Poll::Idle;
    }
    if (tap >= TAP_COUNT) {
        lastTap = TAP_COUNT;
        return Poll::Idle;
    }
    if (tap == lastTap && now - lastMeter < meterPeriodMs) return Poll::Idle;
    if (!readLevels(tap, levels)) return Poll::Error;
    lastMeter = now;
    const bool changed = tap != lastTap || levels.epoch != lastEpoch;
    lastTap = tap;
    lastEpoch = levels.epoch;
    return changed && (levels.flags & TAP_VALID) ? Poll::UpdatedLevels : Poll::Idle;
}
}
#endif
