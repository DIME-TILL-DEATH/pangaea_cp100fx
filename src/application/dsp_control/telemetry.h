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
struct Levels {
    uint8_t tap, flags;
    uint16_t epoch, left, right;
};

bool probe();
bool readBudget(uint32_t& cycles);
bool readLoad(Performance& data);
bool readFaults(Faults& data);
bool readLevels(uint8_t tap, Levels& data);

enum class Poll { Idle, Loaded, UpdatedLevels, Error };
class Telemetry {
    uint32_t lastLoad = 0, lastMeter = 0, lastFaults = 0;
    uint8_t lastTap = TAP_COUNT;
    uint16_t lastEpoch = 0;
public:
    Performance load = {};
    Faults faults = {};
    void restart(uint32_t now);
    Poll poll(uint32_t now, uint8_t tap, Levels& levels);
};
}
