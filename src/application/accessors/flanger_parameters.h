#pragma once
#include "module_descriptor.h"

namespace SlotParameters
{
namespace flangerSchema
{
inline const ModuleDescriptor& description()
{
	static const char* const oscillator[] = { "Triangle", "Sinus" };

	static const Descriptor parameters[] = {
		scalar(0, "Mix", 32),
		enumeration(1, "LFO", 1, oscillator),
		scalar(2, "Rate", 48),
		scalar(3, "Width", 48),
		scalar(4, "Delay", 24),
		scalar(5, "Feedback", 32),
		scalar(6, "HPF", 0)
	};

	static const ModuleDescriptor result = {
		TYPE_FLANGER,
		"Flanger",
		parameters,
		uint8_t(sizeof parameters / sizeof parameters[0]),
		nullptr
	};

	return result;
}
}
}
