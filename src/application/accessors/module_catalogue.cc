#include "slot_parameters.h"
#include "eq_parameters.h"
#include "chorus_parameters.h"
#include "flanger_parameters.h"
#include "phaser_parameters.h"
#include "tremolo_parameters.h"
#include "resonance_filter_parameters.h"
#include "gate_parameters.h"
#include "ir_parameters.h"
#include "nam_parameters.h"

namespace SlotParameters
{
const ModuleDescriptor* module(uint16_t type)
{
	static const ModuleDescriptor none = {TYPE_NONE, "None", nullptr, 0, nullptr};
	switch (type)
	{
	case TYPE_NONE: return &none;
	case TYPE_EQ: return &eqSchema::description();
	case TYPE_CHORUS: return &chorusSchema::description();
	case TYPE_FLANGER: return &flangerSchema::description();
	case TYPE_PHASER: return &phaserSchema::description();
	case TYPE_TREMOLO: return &tremoloSchema::description();
	case TYPE_RESONANCE_FILTER: return &resonance_filterSchema::description();
	case TYPE_GATE: return &gateSchema::description();
	case TYPE_IR: return &irSchema::description();
	case TYPE_NAM_A2FULL: return &namSchema::description();
	default: return nullptr;
	}
}
}
