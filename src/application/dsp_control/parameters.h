#pragma once
#include "wire.h"
#include <stdint.h>

namespace DspControl {
enum class Width : uint8_t { U8 = 1, U16 = 2 };
enum class SubmitResult { Valid, Queued, NotReady, QueueFull, Unsupported, WrongType, OutOfRange };

struct Parameter {
    WireModule module;
    uint8_t address;
    Width width;
    uint16_t value;
};

// MASTER.PARAMS is a snapshot of two independent controls, never a u16.
inline SubmitResult validate(const Parameter& p)
{
    if (p.module == WIRE_GATE) {
        if (p.address > GATE_DECAY_BYTE) return SubmitResult::Unsupported;
        if (p.width != Width::U8) return SubmitResult::WrongType;
        return p.value <= (p.address == GATE_ENABLE ? 1u : unsigned(GATE_MAX))
            ? SubmitResult::Valid : SubmitResult::OutOfRange;
    }
    if (p.module == WIRE_NAM) {
        if (p.address != NAM_ENABLE) return SubmitResult::Unsupported;
        if (p.width != Width::U8) return SubmitResult::WrongType;
        return p.value <= 1u ? SubmitResult::Valid : SubmitResult::OutOfRange;
    }
    if (p.module == WIRE_IR) {
        if (p.address != IR_VOLUME && p.address != IR_PAN && p.address != IR_ENABLE)
            return SubmitResult::Unsupported;
        if (p.width != Width::U8) return SubmitResult::WrongType;
        return p.value <= (p.address == IR_ENABLE ? 1u : unsigned(IR_MAX))
            ? SubmitResult::Valid : SubmitResult::OutOfRange;
    }
    if (p.module != WIRE_MASTER || (p.address != WIRE_LEVEL && p.address != WIRE_EXPRESSION))
        return SubmitResult::Unsupported;
    if (p.width != Width::U8) return SubmitResult::WrongType;
    if (p.value > MASTER_MAX) return SubmitResult::OutOfRange;
    return SubmitResult::Valid;
}

struct MasterSettings {
    uint8_t level, expression;
    bool differsFrom(const MasterSettings& other) const
    {
        return level != other.level || expression != other.expression;
    }
    void apply(const Parameter& command);
};

bool readVolume(MasterSettings& settings);
bool setVolume(const MasterSettings& settings);
bool writeParameter(const Parameter& command);
bool sendChanges(const MasterSettings& requested, const MasterSettings& sent);
}
