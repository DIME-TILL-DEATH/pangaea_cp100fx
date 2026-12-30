#include "backend.h"
#if CP100FX_DSP3
#include "parameters.h"
#include "frame.h"

namespace DspControl {
void MasterSettings::apply(const Parameter& command)
{
    if (command.module != WIRE_MASTER || validate(command) != SubmitResult::Valid) return;
    if (command.address == WIRE_LEVEL) level = command.value;
    else expression = command.value;
}

bool readVolume(MasterSettings& settings)
{
    uint8_t data[MASTER_BYTES];
    if (!DspFrame::read(WIRE_MASTER, WIRE_PARAMS, data, sizeof data)) return false;
    if (data[MASTER_LEVEL_OFFSET] > MASTER_MAX || data[MASTER_EXPRESSION_OFFSET] > MASTER_MAX)
        return false;
    settings = {data[MASTER_LEVEL_OFFSET], data[MASTER_EXPRESSION_OFFSET]};
    return true;
}

bool setVolume(const MasterSettings& settings)
{
    if (settings.level > MASTER_MAX || settings.expression > MASTER_MAX) return false;
    uint8_t data[MASTER_BYTES];
    data[MASTER_LEVEL_OFFSET] = settings.level;
    data[MASTER_EXPRESSION_OFFSET] = settings.expression;
    return DspFrame::write(WIRE_MASTER, WIRE_PARAMS, data, sizeof data);
}

bool writeParameter(const Parameter& command)
{
    if (validate(command) != SubmitResult::Valid) return false;
    uint8_t data[2];
    DspFrame::writeU16LE(data, command.value);
    return DspFrame::write(command.module, command.address, data, unsigned(command.width));
}

bool readSlotStatus(WireModule module, SlotStatus& status)
{
    uint8_t body[SLOT_STATUS_BYTES];
    if (!wire_is_slot(module) || !DspFrame::read(module, SLOT_STATUS, body, sizeof body) ||
        body[SLOT_RESULT_OFFSET] > SLOT_UNSUPPORTED || body[SLOT_PARAM_OFFSET] >= SLOT_SCALAR_COUNT)
        return false;
    status.sequence = DspFrame::readU16LE(body + SLOT_SEQ_OFFSET);
    status.parameter = body[SLOT_PARAM_OFFSET];
    status.result = body[SLOT_RESULT_OFFSET];
    status.value = DspFrame::readU16LE(body + SLOT_VALUE_OFFSET);
    status.boundType = DspFrame::readU16LE(body + SLOT_BOUND_OFFSET);
    return status.boundType <= TYPE_NAM_A2LIGHT;
}

bool writePresetMode(uint16_t mode, uint16_t& active, uint16_t& result)
{
    uint8_t body[MODE_STATUS_BYTES];
    if (!writeParameter({WIRE_SYSTEM, WIRE_PRESET_MODE, Width::U16, mode}) ||
        !DspFrame::read(WIRE_SYSTEM, WIRE_PRESET_MODE, body, sizeof body) ||
        DspFrame::readU16LE(body + 2) != mode) return false;
    active = DspFrame::readU16LE(body);
    result = DspFrame::readU16LE(body + 4);
    return active <= WIRE_A2FULL && result <= SLOT_UNSUPPORTED;
}

bool sendChanges(const MasterSettings& requested, const MasterSettings& sent)
{
    const bool levelChanged = requested.level != sent.level;
    const bool expressionChanged = requested.expression != sent.expression;
    if (levelChanged && expressionChanged) return setVolume(requested);
    if (levelChanged) return writeParameter({WIRE_MASTER, WIRE_LEVEL, Width::U8, requested.level});
    if (expressionChanged) return writeParameter({WIRE_MASTER, WIRE_EXPRESSION, Width::U8, requested.expression});
    return true;
}
}
#endif
