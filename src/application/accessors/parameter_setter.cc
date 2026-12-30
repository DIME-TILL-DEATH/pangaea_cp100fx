#include "parameter_setter.h"
#include "console_helpers.h"
#include "sharc_task.h"
#include "slot_parameters.h"

void default_param_setter(const TParamDescriptor& descriptor, uint32_t value)
{
	auto& current = *static_cast<uint8_t*>(descriptor.ptr);

	if (value <= UINT8_MAX)
	{
		current = uint8_t(value);
		if (descriptor.dspPosition != NOT_SEND_POS)
			SharcTask->setParameter(descriptor.dspAddress, descriptor.dspPosition, current);
	}

	console_printf("%s\r%02x\n", descriptor.handlerStr, current);
}

void apply_descriptor(const TParamDescriptor& descriptor, uint8_t byteSize, int32_t offset)
{
	if (!descriptor.ptr || !byteSize || byteSize > sizeof(uint32_t)) return;

	if (descriptor.setterHandler)
	{
		uint32_t value = 0;
		kgp_sdk_libc::memcpy(&value, descriptor.ptr, byteSize);
		descriptor.setterHandler(value);
		return;
	}
#ifdef __STEREO_MOD__
	// Only callback-free legacy controls use byte positions and display offsets.
	if (descriptor.dspPosition == NOT_SEND_POS) return;
	const auto* bytes = static_cast<const uint8_t*>(descriptor.ptr);
	for (uint8_t i = 0; i < byteSize; ++i)
	{
		if (descriptor.dspPosition == PARAM_EQUAL_POS)
			SharcTask->setParameter(descriptor.dspAddress, bytes[i] + offset, 0);
		else
			SharcTask->setParameter(descriptor.dspAddress, descriptor.dspPosition + i,
									bytes[byteSize - 1 - i] + offset);
	}
#else
	(void)offset;
#endif
}

// Bridge existing byte-based Console/GUI descriptors to the slot model.
void setModuleParameter(const TParamDescriptor& desc, SlotParameters::ParameterRef ref, uint32_t value)
{
	if (value <= UINT16_MAX) SlotParameters::set(ref, uint16_t(value));

	uint16_t accepted = 0;
	if (SlotParameters::get(ref, accepted)) *static_cast<uint8_t*>(desc.ptr) = uint8_t(accepted);

	console_printf("%s\r%02x\n", desc.handlerStr, unsigned(accepted));
}
