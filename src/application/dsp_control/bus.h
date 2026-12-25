#pragma once
#include <stdint.h>

// Only the DSP task may acquire SPI2. begin() selects the DSP, release()
// deasserts CS, end() restores the codec even after a partial transfer.
namespace DspBus {
bool init();
void readyIrq();
// Poll only between frames. Detect reloads even across a task scheduling gap.
bool audioReady();
bool begin();
bool exchange(uint8_t tx, uint8_t& rx);
bool waitSignal(bool high);
bool release();
void end();
}
