#include "slot_parameters.h"
#include "sharc_task.h"
#include "../preset_configuration.h"

namespace SlotParameters
{
const Descriptor* descriptor(ParameterRef ref)
{
	if (!Preset::activeConfiguration().allows(ref.slot, ref.expectedType)) return nullptr;

	const auto* m = module(ref.expectedType);
	if (!m) return nullptr;

	for (unsigned i = 0; i < m->count; ++i)
		if (m->parameters[i].parameter == ref.parameter) return &m->parameters[i];

	return nullptr;
}

uint16_t encode(const Descriptor& d, int32_t value)
{
	if (d.encoding == Encoding::SignedByte) return uint8_t(int8_t(value));
	if (d.encoding == Encoding::Gain) return uint16_t(value + 15);
	return uint16_t(value);
}

int32_t decode(const Descriptor& d, uint16_t value)
{
	if (d.encoding == Encoding::SignedByte) return int8_t(uint8_t(value));
	if (d.encoding == Encoding::Gain) return int32_t(value) - 15;
	return value;
}

bool valid(ParameterRef ref, uint16_t value)
{
	if (!Preset::activeConfiguration().allows(ref.slot, ref.expectedType)) return false;

	if (ref.parameter == SLOT_ENABLE) return value <= 1u && (ref.expectedType != TYPE_NONE || !value);
	const auto* d = descriptor(ref);
	if (!d || (d->encoding == Encoding::SignedByte && value > 255u)) return false;

	const int32_t v = decode(*d, value);
	return v >= d->minimum && v <= d->maximum;
}

namespace
{
struct State
{
	uint16_t values[SLOT_SCALAR_COUNT]{};
};
State states[WIRE_SLOT_COUNT];
bool initialized = false;

void defaults(State& state, uint16_t type)
{
	state = State{};
	state.values[SLOT_TYPE] = type;

	const auto* m = module(type);
	if (!m) return;

	for (unsigned i = 0; i < m->count; ++i)
	{
		const auto& d = m->parameters[i];
		state.values[d.parameter] = encode(d, d.initial);
	}
}

void init()
{
	if (initialized) return;

	const auto& config = Preset::activeConfiguration();
	for (unsigned i = 0; i < config.slotCount; ++i)
		defaults(states[config.slots[i].id], config.slots[i].defaultType);

	initialized = true;
}

bool accepted(DspControl::SubmitResult result)
{
	return result == DspControl::SubmitResult::Queued;
}
}

bool get(uint8_t slot, uint8_t parameter, uint16_t& value)
{
	init();

	if (!Preset::activeConfiguration().slot(slot) || parameter >= SLOT_SCALAR_COUNT) return false;

	const auto& s = states[slot];
	const uint16_t type = s.values[SLOT_TYPE];

	if (parameter == SLOT_TYPE || parameter == SLOT_ENABLE)
	{
		// NAM loader owns activation and loaded/enable acknowledgement.
		if (slot == SLOT_NAM && parameter == SLOT_ENABLE)
			value = SharcTask && SharcTask->namEnabled() ? 1u : 0u;
		else value = s.values[parameter];
		return true;
	}

	if (!descriptor({slot, type, parameter})) return false;
	value = s.values[parameter];
	return true;
}

bool get(ParameterRef ref, uint16_t& value)
{
	uint16_t type = TYPE_NONE;
	return get(ref.slot, SLOT_TYPE, type) && type == ref.expectedType &&
		   get(ref.slot, ref.parameter, value);
}

bool selectType(uint8_t slot, uint16_t type, bool enabled)
{
	init();

	if (!SharcTask || !Preset::activeConfiguration().allows(slot, type) || (type == TYPE_NONE && enabled)) return false;

	const auto* entry = Preset::activeConfiguration().slot(slot);
	if (!entry || !entry->assignable) return false;

	if (!accepted(SharcTask->selectSlotType(slot, type, enabled))) return false;

	auto& s = states[slot];
	if (s.values[SLOT_TYPE] != type) defaults(s, type);
	s.values[SLOT_ENABLE] = enabled;
	return true;
}

bool set(ParameterRef ref, uint16_t value)
{
	init();

	uint16_t type = TYPE_NONE;
	if (!SharcTask || !get(ref.slot, SLOT_TYPE, type) || type != ref.expectedType ||
		!valid(ref, value)) return false;

	if (!accepted(SharcTask->setParameter(static_cast<WireModule>(WIRE_SLOT_BASE + ref.slot),
										 ref.parameter, value))) return false;

	states[ref.slot].values[ref.parameter] = value;
	return true;
}

uint32_t status(uint8_t slot)
{
	return SharcTask ? SharcTask->slotStatus(slot) : uint32_t(SLOT_UNSUPPORTED) << 16;
}

bool enabled(uint8_t slot)
{
	uint16_t v = 0;
	return get(slot, SLOT_ENABLE, v) && v != 0;
}
}
