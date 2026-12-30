#pragma once
#include "module_descriptor.h"

namespace SlotParameters
{
namespace eqSchema
{
inline const ModuleDescriptor& description()
{
	static const Descriptor parameters[] = {
		gain(0, "Gain 1"),
		gain(1, "Gain 2"),
		gain(2, "Gain 3"),
		gain(3, "Gain 4"),
		gain(4, "Gain 5"),
		scalar(5, "HPF", 0),
		scalar(6, "LPF", 0),
		signedByte(7, "Freq 1", -100, 100),
		signedByte(8, "Freq 2", -100, 100),
		signedByte(9, "Freq 3", -100, 100),
		signedByte(10, "Freq 4", -100, 100),
		signedByte(11, "Freq 5", -100, 100),
		signedByte(12, "Q 1", -60, 120),
		signedByte(13, "Q 2", -60, 120),
		signedByte(14, "Q 3", -60, 120),
		signedByte(15, "Q 4", -60, 120),
		signedByte(16, "Q 5", -60, 120)
	};

	static const ModuleDescriptor result = {
		TYPE_EQ,
		"EQ",
		parameters,
		uint8_t(sizeof parameters / sizeof parameters[0]),
		nullptr
	};

	return result;
}
}
}
