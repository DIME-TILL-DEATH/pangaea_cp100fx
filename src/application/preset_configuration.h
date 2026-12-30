#pragma once
#include "dsp_control/wire.h"
#include "dsp_control/backend.h"
#include <stdint.h>

namespace Preset
{
enum class Type : uint16_t
{
	CLASSIC = WIRE_CLASSIC,
	A2LIGHT = WIRE_A2LIGHT,
	A2FULL = WIRE_A2FULL
};

constexpr uint8_t NoSlot = 0xff;

struct Slot
{
	uint8_t id;
	uint16_t defaultType;
	bool assignable;
};

struct FxGroup
{
	uint8_t eqSlot, fxSlot;
	const uint16_t* types;
	uint8_t count;
};

struct Configuration
{
	Type type;
	bool prePost;
	bool implemented;

	const Slot* slots;
	uint8_t slotCount;

	const FxGroup* groups;
	uint8_t groupCount;

	const Slot* slot(uint8_t id) const
	{
		for (unsigned i = 0; i < slotCount; ++i)
			if (slots[i].id == id)
				return slots + i;
		return nullptr;
	}

	bool allows(uint8_t id, uint16_t module) const
	{
		const auto* entry = slot(id);
		if (!entry || !implemented) return false;
		if (!entry->assignable) return entry->defaultType == module;

		for (unsigned i = 0; i < groupCount; ++i)
		{
			const auto& group = groups[i];
			if (id == group.eqSlot) return module == TYPE_NONE || module == TYPE_EQ;
			if (id == group.fxSlot)
			{
				for (unsigned j = 0; j < group.count; ++j)
					if (group.types[j] == module)
						return true;
			}
		}

		return false;
	}
};

inline const Configuration& configuration(Type type)
{
	static const uint16_t mono[] = { TYPE_NONE, TYPE_CHORUS, TYPE_FLANGER, TYPE_PHASER, TYPE_TREMOLO, TYPE_RESONANCE_FILTER };
	static const uint16_t stereo[] = { TYPE_NONE, TYPE_CHORUS, TYPE_FLANGER, TYPE_PHASER, TYPE_TREMOLO };

	static const FxGroup fullGroups[] = {
		{SLOT_EQ1, SLOT_FX1, mono, uint8_t(sizeof mono / sizeof mono[0])},
		{SLOT_EQ2, SLOT_FX2, stereo, uint8_t(sizeof stereo / sizeof stereo[0])}
	};

	static const Slot fullSlots[] = {
		{SLOT_EQ1, TYPE_NONE, true},
		{SLOT_FX1, TYPE_NONE, true},
		{SLOT_NAM, TYPE_NAM_A2FULL, false},
		{SLOT_GATE, TYPE_GATE, false},
		{SLOT_IR, TYPE_IR, false},
		{SLOT_EQ2, TYPE_NONE, true},
		{SLOT_FX2, TYPE_NONE, true},
		{SLOT_RV, TYPE_NONE, false}
	};

	static const Configuration classic = {Type::CLASSIC, true, true, nullptr, 0, nullptr, 0};
	static const Configuration light = {Type::A2LIGHT, false, false, nullptr, 0, nullptr, 0};
	static const Configuration full = {Type::A2FULL, false, true, fullSlots,
		uint8_t(sizeof fullSlots / sizeof fullSlots[0]), fullGroups, 2};

	switch (type)
	{
	case Type::CLASSIC: return classic;
	case Type::A2LIGHT: return light;
	case Type::A2FULL: return full;
	}
	return classic;
}

// Until mode switching is supported, the boot profile remains active.
// No changes to the packed legacy preset storage layout.
inline Type activeType()
{
#if CP100FX_DSP3
	return Type::A2FULL;
#else
	return Type::CLASSIC;
#endif
}
inline const Configuration& activeConfiguration()
{
	return configuration(activeType());
}
}
