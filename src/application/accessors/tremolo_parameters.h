#pragma once
#include "module_descriptor.h"

namespace SlotParameters
{
namespace tremoloSchema
{
inline const ModuleDescriptor& description()
{
	static const char* const tremoloWave[] = { "Sin", "Square", "Sawtooth" };
	static const char* const stereoMode[] = { "Mono", "Stereo" };

	static const Descriptor parameters[] = {
		scalar(0, "Depth", 48),
		scalar(1, "Rate", 48),
		scalar(2, "LFO Mod", 48),
		enumeration(3, "Channels", 0, stereoMode),
		enumeration(6, "LFO", 0, tremoloWave),
		milliseconds()
	};

	static const ModuleDescriptor result = {
		TYPE_TREMOLO,
		"Tremolo",
		parameters,
		uint8_t(sizeof parameters / sizeof parameters[0]),
		nullptr
	};

	return result;
}
}
}
