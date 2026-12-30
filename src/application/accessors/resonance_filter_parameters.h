#pragma once
#include "module_descriptor.h"

namespace SlotParameters
{
namespace resonance_filterSchema
{
inline const ModuleDescriptor& description()
{
	static const char* const filters[] = { "LPF", "HPF", "BPF" };
	static const char* const modulation[] = { "LFO", "Dyn", "Ext" };
	static const char* const rfWave[] = { "Tri", "Rand", "Rand/2", "Rand/3", "Rand/4", "Rand/6", "Rand/8" };

	static const Descriptor parameters[] = {
		scalar(0, "Mix", 63),
		enumeration(1, "Filter", 0, filters),
		enumeration(2, "Mod", 0, modulation),
		scalar(3, "Rate", 48),
		scalar(4, "HPF", 32),
		scalar(5, "LPF", 64),
		scalar(6, "Reson.", 32),
		scalar(7, "Thresh", 32),
		scalar(8, "Attack", 16),
		scalar(9, "Release", 32),
		scalar(10, "Volume", 32),
		scalar(11, "External", 64),
		enumeration(12, "LFO", 0, rfWave),
		milliseconds()
	};

	static const ModuleDescriptor result = {
		TYPE_RESONANCE_FILTER,
		"Res.Filter",
		parameters,
		uint8_t(sizeof parameters / sizeof parameters[0]),
		nullptr
	};

	return result;
}
}
}
