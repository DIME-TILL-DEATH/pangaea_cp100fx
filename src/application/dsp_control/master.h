#pragma once
#include "wire.h"
#include <stdint.h>

namespace DspMaster {
struct Performance {
    uint32_t sequence, blocks, budget, windows, average, windowPeak, last, peak;
};
struct Levels {
    uint8_t tap, flags;
    uint16_t epoch, left, right;
};

// TSharcTask only. A failed transfer never exposes a partial read.
bool probe();
bool readVolume(uint8_t& master, uint8_t& expression);
bool setVolume(uint8_t master, uint8_t expression);
bool setControl(uint8_t param, uint8_t value);
bool readBudget(uint32_t& cycles);
bool readLoad(Performance& data);
bool readFaults(uint32_t (&fields)[8]);
bool readLevels(uint8_t tap, Levels& data);
}
