#pragma once
#include "master.h"

namespace DspControl {
// Initialize once on MCU boot. Retain the requested gain across DSP reloads.
uint8_t start(uint8_t storedMaster);
void requestMaster(uint8_t value);
void requestExpression(uint8_t value);
struct Diagnostics {
    bool online;
    uint32_t sessions, errors, budget, average, peak, windows, blocks;
    uint32_t faults[8];
    uint8_t level, expression;
};
extern volatile Diagnostics diagnostics;

// One exchange per pass, no delays or SPI operations outside the owner task.
// Time base: 1 kHz FreeRTOS ticks. True means a fresh valid display sample.
bool service(bool ready, uint32_t now, uint8_t tap, DspMaster::Levels& levels);
}
