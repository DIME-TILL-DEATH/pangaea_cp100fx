#pragma once
#include "preset.h"
#include "modules.h"
#include "../../../preset_configuration.h"
#include "../../../accessors/slot_parameters.h"

// Same editors for legacy EQ and a fixed-position A2-Full EQ. Local
// positions are the algorithm's positions, not legacy preset byte offsets.
namespace EqBinding
{
constexpr uint8_t Legacy = 0xff;

inline bool slotBound(uint8_t slot)
{
	return Preset::activeConfiguration().allows(slot, TYPE_EQ);
}

inline bool showPrePost(uint8_t slot)
{
	return slot == Legacy && Preset::activeConfiguration().prePost;
}

inline uint8_t get(uint8_t slot, unsigned local)
{
	if (slotBound(slot))
	{
		uint16_t value = local < 5 ? 15 : 0;
		SlotParameters::get({slot, TYPE_EQ, uint8_t(SLOT_LOCAL_BASE + local)}, value);
		return uint8_t(value);
	}

	if (local < 5) return currentPreset.paramData.eq_gain[local];
	if (local == 5) return currentPreset.paramData.hpf;
	if (local == 6) return currentPreset.paramData.lpf;
	if (local < 12) return currentPreset.paramData.eq_freq[local - 7];
	if (local < 17) return currentPreset.paramData.eq_q[local - 12];
	if (local == 17) return currentPreset.paramData.presence;
	if (local == 18) return currentPreset.paramData.eq_pre_post;
	return 0;
}

inline void set(uint8_t slot, unsigned local, uint8_t value)
{
	if (slotBound(slot))
	{
		SlotParameters::set({slot, TYPE_EQ, uint8_t(SLOT_LOCAL_BASE + local)}, value);
		return;
	}

	if (local < 5) eq_gain_setter((local << 16)|value);
	else if (local == 5) hpf_freq_setter(value);
	else if (local == 6) lpf_freq_setter(value);
	else if (local < 12) eq_freq_setter(((local - 7) << 16)|value);
	else if (local < 17) eq_q_setter(((local - 12) << 16)|value);
	else if (local == 17) amp_presence_setter(value);
	else if (local == 18) eq_position_setter(value);
}
}
