#pragma once
#include "module_descriptor.h"

namespace SlotParameters
{
// Lookup is implemented by the separate catalogue of module-owned schemas.
const ModuleDescriptor* module(uint16_t type);
const Descriptor* descriptor(ParameterRef ref);
uint16_t encode(const Descriptor& descriptor, int32_t value);
int32_t decode(const Descriptor& descriptor, uint16_t value);
bool valid(ParameterRef ref, uint16_t value);

// All model mutations execute in UITask, through the existing setter path.
// No SPI or audio context pointers. Type change and optional enable enqueue
// atomically; the SharcTask owns only a separate delivery/replay cache.
bool get(uint8_t slot, uint8_t parameter, uint16_t& value);
bool get(ParameterRef ref, uint16_t& value);
bool set(ParameterRef ref, uint16_t value);
bool selectType(uint8_t slot, uint16_t type, bool enabled);
uint32_t status(uint8_t slot);
bool enabled(uint8_t slot);
}
