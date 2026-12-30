#pragma once
#include "module_descriptor.h"

namespace SlotParameters
{
namespace phaserSchema
{
inline const ModuleDescriptor& description()
{
	static const char* const stages[] = { "4", "6", "8", "10", "12" };

	static const Descriptor parameters[] = {
		scalar(0, "Mix", 32),
		scalar(1, "Rate", 48),
		scalar(2, "Center", 48),
		scalar(3, "Width", 64),
		scalar(4, "Feedback", 32),
		enumeration(5, "Stages", 2, stages),
		scalar(6, "HPF", 0)
	};

	static const ModuleDescriptor result = {
		TYPE_PHASER,
		"Phaser",
		parameters,
		uint8_t(sizeof parameters / sizeof parameters[0]),
		nullptr
	};

	return result;
}
}
}
