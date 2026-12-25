#pragma once
#include "master.h"

namespace DspControl {
// The two single-byte requests are updated independently by UI/ADC.
// Only the bus task consumes them. 0xff leaves the bench gain untouched.
void requestMaster(uint8_t value);
void requestExpression(uint8_t value);
struct Diagnostics {
    bool online;
    uint32_t errors, budget, average, peak, windows, blocks;
    uint8_t level, expression;
};
extern volatile Diagnostics diagnostics;

// One exchange per pass, no delays or SPI operations outside the owner task.
// Time base: 1 kHz FreeRTOS ticks. True means a fresh valid display sample.
bool service(bool codecRunning, uint32_t now, uint8_t tap, DspMaster::Levels& levels);
}
