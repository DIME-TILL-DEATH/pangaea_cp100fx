#pragma once
#include "module_descriptor.h"

namespace SlotParameters
{
namespace chorusSchema
{
inline const ModuleDescriptor& description()
{
	static const char* const chorusVariants[] = { "Chorus", "Chorus S", "Chorus x3", "Chorus x3 S", "Detune", "MidSide Dub" };

	static const Descriptor parameters[] = {
		scalar(0, "Mix", 32),
		scalar(1, "Rate", 48),
		scalar(2, "Width", 48),
		scalar(3, "Delay", 32),
		enumeration(4, "Variant", 0, chorusVariants),
		scalar(5, "HPF", 0)
	};

	static const ModuleDescriptor result = {
		TYPE_CHORUS,
		"Chorus",
		parameters,
		uint8_t(sizeof parameters / sizeof parameters[0]),
		nullptr
	};

	return result;
}
}
}
