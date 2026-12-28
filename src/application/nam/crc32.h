#pragma once
#include <stdint.h>

namespace Nam {
inline uint32_t extendCrc32(uint32_t crc, const uint8_t* data, unsigned size)
{
    while (size--) {
        crc ^= *data++;
        for (unsigned bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ ((crc & 1u) ? 0xedb88320u : 0u);
    }
    return crc;
}

}
