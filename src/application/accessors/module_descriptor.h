#pragma once
#include "../dsp_control/wire.h"
#include <stdint.h>

namespace SlotParameters
{
enum class Encoding : uint8_t
{
	Scalar,
	SignedByte,
	Enum,
	Milliseconds,
	Gain
};

struct Descriptor
{
	uint8_t parameter;
	const char* name;

	int32_t minimum, maximum, initial;

	Encoding encoding;
	const char* const* labels;
};

struct ParameterRef
{
	uint8_t slot;
	uint16_t expectedType;
	uint8_t parameter;
};

struct ContainerDescriptor
{
	uint8_t id, format;
	const char* name;
	uint32_t bytes;
};

struct ModuleDescriptor
{
	uint16_t type;
	const char* name;

	const Descriptor* parameters;
	uint8_t count;

	const ContainerDescriptor* container;
};

// Shared metadata construction, independent of the runtime instance owner.
constexpr uint8_t local(unsigned position)
{
	return uint8_t(SLOT_LOCAL_BASE + position);
}

constexpr Descriptor scalar(unsigned p, const char* name, int32_t initial)
{
	return Descriptor{local(p), name, 0, 127, initial, Encoding::Scalar, nullptr};
}

template<unsigned N>
constexpr Descriptor enumeration(unsigned p, const char* name, int32_t initial, const char* const (&labels)[N])
{
	return Descriptor{local(p), name, 0, int32_t(N - 1), initial, Encoding::Enum, labels};
}

constexpr Descriptor gain(unsigned p, const char* name)
{
	return Descriptor{local(p), name, -15, 15, 0, Encoding::Gain, nullptr};
}

constexpr Descriptor signedByte(unsigned p, const char* name, int32_t minimum, int32_t maximum)
{
	return Descriptor{local(p), name, minimum, maximum, 0, Encoding::SignedByte, nullptr};
}

constexpr Descriptor milliseconds()
{
	return Descriptor{SLOT_TIME_MS, "Time ms", 0, 65535, 0, Encoding::Milliseconds, nullptr};
}
}
