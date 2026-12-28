#pragma once
#include "bulk_transfer.h"
namespace Ir {
enum class Result { Playing, Invalid, LinkError, DspError, Timeout };
// Exactly 4096 padded PCM24 little-endian samples. FileSystemTask only.
Result upload(const uint8_t* pcm, unsigned bytes, DspControl::BulkLink& link, uint16_t id);
}
