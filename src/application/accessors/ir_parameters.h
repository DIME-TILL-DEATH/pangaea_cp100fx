#pragma once
#include "module_descriptor.h"

namespace SlotParameters
{
namespace irSchema
{
inline const ModuleDescriptor& description()
{
	static const Descriptor parameters[] = {
		scalar(0, "Volume", IR_DEFAULT_VOLUME),
		scalar(1, "Pan", IR_CENTER)
	};

	static const ContainerDescriptor container = { 0, IR_PCM24, "IR coefficients", IR_IMAGE_BYTES };

	static const ModuleDescriptor result = {
		TYPE_IR,
		"IR",
		parameters,
		uint8_t(sizeof parameters / sizeof parameters[0]),
		&container
	};

	return result;
}
}
}
