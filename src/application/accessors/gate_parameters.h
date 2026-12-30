#pragma once
#include "module_descriptor.h"

namespace SlotParameters
{
namespace gateSchema
{
inline const ModuleDescriptor& description()
{
	static const Descriptor parameters[] = {
		scalar(0, "Thresh", GATE_DEFAULT_THRESHOLD),
		scalar(1, "Attack", GATE_DEFAULT_ATTACK),
		scalar(2, "Decay", GATE_DEFAULT_DECAY)
	};

	static const ModuleDescriptor result = {
		TYPE_GATE,
		"Gate",
		parameters,
		uint8_t(sizeof parameters / sizeof parameters[0]),
		nullptr
	};

	return result;
}
}
}
