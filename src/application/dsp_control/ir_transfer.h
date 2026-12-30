#pragma once
#include "bulk_transfer.h"
namespace Ir {
enum class Result { Playing, Invalid, LinkError, DspError, Timeout };
// Exactly 4096 padded PCM24 little-endian samples. FileSystemTask only.
// Reuse may return an already installed image with identical CRC, even
// when bypassed. The caller owns the requested enable state.
// Debugger-only snapshot; not a new display or protocol field.
extern volatile uint8_t lastCommand, lastDspState, lastDspError;
extern volatile bool lastStatusValid;
Result upload(const uint8_t* pcm, unsigned bytes, DspControl::BulkLink& link,
              uint16_t id, bool reusePlaying = false);
}
