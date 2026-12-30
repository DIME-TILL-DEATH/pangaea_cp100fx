#pragma once
#include "module_descriptor.h"

namespace SlotParameters
{
namespace namSchema
{
inline const ModuleDescriptor& description()
{
	static const ContainerDescriptor container = { 0, NAM_PROFILE_FULL, "NAM weights", NAM_IMAGE_BYTES };

	static const ModuleDescriptor result = {
		TYPE_NAM_A2FULL,
		"NAM",
		nullptr,
		0,
		&container
	};

	return result;
}
}
}
