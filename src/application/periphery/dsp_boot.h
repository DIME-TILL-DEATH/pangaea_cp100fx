#pragma once
#include "dsp_pins.h"

namespace DspBoot {
// Before the RTOS tick starts. Bound each stalled wait, including a halted
// debugger or an LDR whose trailing padding is never clocked out by the DSP.
inline bool waitFor(uint16_t mask, uint16_t expected)
{
    for (uint32_t remaining = 4000000; remaining; --remaining)
        if ((SPI2->SR & mask) == expected) return true;
    return false;
}

inline void stream(const uint8_t *image, const uint8_t *end)
{
    // Four dummy octets total during the read opcode and 24-bit address.
    for (unsigned i = 1; i < 4; ++i) {
        if (!waitFor(SPI_SR_TXE, SPI_SR_TXE)) return;
        SPI2->DR = 0;
    }
    while (image != end) {
        if (!waitFor(SPI_SR_TXE, SPI_SR_TXE)) return;
        SPI2->DR = *image++;
    }
    // TXE alone only indicates transfer to the shift register.
    waitFor(SPI_SR_TXE | SPI_SR_BSY, SPI_SR_TXE);
}

// ADSP-21489 master boot, HRM 24-12..14. The MCU emulates a serial flash.
// Stream the binary without byte swaps. READY + INFO determine actual success.
inline void load(const uint8_t *image, const uint8_t *end)
{
    SPI_NSSInternalSoftwareConfig(SPI2, SPI_NSSInternalSoft_Reset);
    SPI_Cmd(SPI2, ENABLE);
    SPI2->DR = 0; // Preload before releasing RESET.
    GPIO_SetBits(pinAdspReset.port, pinAdspReset.pin);
    stream(image, end);
    SPI_Cmd(SPI2, DISABLE);
    (void)SPI2->DR; // Discard the unused boot command stream and clear OVR.
    (void)SPI2->SR;
}
}
