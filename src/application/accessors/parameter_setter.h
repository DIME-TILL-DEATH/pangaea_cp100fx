#pragma once
#include "module_parameter.h"

void default_param_setter(const TParamDescriptor& descriptor, uint32_t value);
void apply_descriptor(const TParamDescriptor& descriptor, uint8_t byteSize, int32_t offset);

#include "module_descriptor.h"
void setModuleParameter(const TParamDescriptor& descriptor, SlotParameters::ParameterRef ref, uint32_t value);
