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
    if (wire_is_slot(p.module)) {
        const unsigned slot = unsigned(p.module) - WIRE_SLOT_BASE;
        if (slot >= A2FULL_SLOT_COUNT || p.address >= SLOT_SCALAR_COUNT)
            return SubmitResult::Unsupported;
        if (p.width != Width::U16) return SubmitResult::WrongType;
        if (p.address == SLOT_TYPE)
            return wire_type_allowed(slot, p.value) ? SubmitResult::Valid : SubmitResult::Unsupported;
        if (p.address == SLOT_ENABLE)
            return p.value <= 1u ? SubmitResult::Valid : SubmitResult::OutOfRange;
        if (slot == SLOT_GATE)
            return p.address > GATE_DECAY_BYTE ? SubmitResult::Unsupported :
                p.value <= GATE_MAX ? SubmitResult::Valid : SubmitResult::OutOfRange;
        if (slot == SLOT_IR)
            return p.address > IR_PAN ? SubmitResult::Unsupported :
                p.value <= IR_MAX ? SubmitResult::Valid : SubmitResult::OutOfRange;
        if (slot == SLOT_NAM || slot == SLOT_RV) return SubmitResult::Unsupported;
        return SubmitResult::Valid; // algorithm-local validation follows in adapter/DSP
    }
    if (p.module == WIRE_SYSTEM && p.address == WIRE_PRESET_MODE) {
        if (p.width != Width::U16) return SubmitResult::WrongType;
        return p.value <= WIRE_A2FULL ? SubmitResult::Valid : SubmitResult::OutOfRange;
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
struct SlotStatus {
    uint16_t sequence, value, boundType;
    uint8_t parameter, result;
};
bool readSlotStatus(WireModule module, SlotStatus& status);
bool writePresetMode(uint16_t mode, uint16_t& active, uint16_t& result);
bool sendChanges(const MasterSettings& requested, const MasterSettings& sent);
}
