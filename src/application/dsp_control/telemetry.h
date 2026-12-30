#pragma once
#include "wire.h"
#include <stdint.h>

namespace DspControl {
struct Performance {
    uint32_t sequence, blocks, budget, windows, average, windowPeak, last, peak;
};
struct Faults {
    uint32_t sequence, handlerOverBudget, overBudget, lateEntry, repeatedHalf,
             rxReused, txActiveAfterPack, mode1Failures;
};
struct MemoryReport {
    uint32_t status, testedWords, availableWords, sdclkHz, offset, expected, observed, sdstat;
    bool fullPass() const {
        return status == CP100FX_SDRAM_READY && testedWords == 0x800000u &&
            availableWords == 0x800000u - 0x3200u;
    }
};
struct Levels {
    uint8_t tap, flags;
    uint16_t epoch, left, right;
};

bool probe();
bool readBudget(uint32_t& cycles);
bool readLoad(Performance& data);
bool readFaults(Faults& data);
bool readMemory(MemoryReport& data);
bool readLevels(uint8_t tap, Levels& data);

enum class Poll { Idle, Loaded, UpdatedLevels, Error };
class Telemetry {
    uint32_t lastLoad = 0, lastMeter = 0, lastFaults = 0;
    bool memoryPending = true;
    uint8_t lastTap = TAP_COUNT;
    uint16_t lastEpoch = 0;
public:
    Performance load = {};
    Faults faults = {};
    MemoryReport memory = {};
    // Single-word snapshot for other tasks; -1 means no valid report.
    volatile int memoryStatus = -1;
    void invalidateMemory() { memoryStatus = -1; }
    void restart(uint32_t now);
    Poll poll(uint32_t now, uint8_t tap, Levels& levels);
};
}
