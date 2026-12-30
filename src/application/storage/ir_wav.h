#pragma once
#include "ff.h"
#include <stdint.h>
namespace Ir
{
// Destination is IR_IMAGE_BYTES bytes. PCM24 little-endian, 48 kHz mono.
struct WavFormat
{
	uint32_t sampleRate;
	uint16_t bits, channels, encoding;
	bool unsupported;
};

bool readWav(FIL& file, uint8_t* pcm, WavFormat* detected = nullptr);
}
