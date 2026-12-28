#pragma once
#include "wire.h"
#include <stdint.h>

namespace DspFrame {
#if defined(__DEV_BOARD__) && defined(DSP_BOOT_DEBUG)
// Diagnostic for the last frame; only the SPI owner reads or writes it.
const char* lastError();
#endif
// Only the owner task may call these functions. A failed read leaves data intact.
bool read(WireModule module, uint8_t parameter, uint8_t *data, unsigned size);
bool write(WireModule module, uint8_t parameter, const uint8_t *data, unsigned size);

inline uint16_t readU16LE(const uint8_t *p)
{
    return uint16_t(p[0]) | (uint16_t(p[1]) << 8);
}

inline uint32_t readU32LE(const uint8_t *p)
{
    return readU16LE(p) | (uint32_t(readU16LE(p + 2)) << 16);
}

inline void writeU16LE(uint8_t *p, uint16_t value)
{
    p[0] = uint8_t(value);
    p[1] = uint8_t(value >> 8);
}

inline void writeU32LE(uint8_t *p, uint32_t value)
{
    writeU16LE(p, uint16_t(value));
    writeU16LE(p + 2, uint16_t(value >> 16));
}
}
