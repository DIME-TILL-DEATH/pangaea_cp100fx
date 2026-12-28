#pragma once
#include "ff.h"
#include <stdint.h>
namespace Ir {
// Destination is IR_IMAGE_BYTES bytes. PCM24 little-endian, 48 kHz mono.
bool readWav(FIL& file, uint8_t* pcm);
}
