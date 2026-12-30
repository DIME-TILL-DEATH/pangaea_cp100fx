#include "parameter_setter.h"
#include "../dsp_control/backend.h"
#include "gate_setters.h"

#include "console_helpers.h"

#include "preset.h"
#include "modules.h"
#include "module_parameter.h"

static TParamDescriptor onParamDesc = {
	.ptr = &currentPreset.paramData.switches.gate,
	.handlerStr = "ng_on",
	.dspAddress = DSP_ADDRESS_MODULES_ENABLE,
	.dspPosition = ENABLE_GATE,
	.name = "On",
	.setterHandler = gate_on_setter
};

static TParamDescriptor thresholdParamDesc = {
	.ptr = &currentPreset.paramData.gate.threshold,
	.handlerStr = "ng_th",
	.dspAddress = DSP_ADDRESS_GATE,
	.dspPosition = GATE_THRESHOLD_POS,
	.name = "Thresh",
	.setterHandler = gate_threshold_setter
};

static TParamDescriptor attackParamDesc = {
	.ptr = &currentPreset.paramData.gate.attack,
	.handlerStr = "ng_at",
	.dspAddress = DSP_ADDRESS_GATE,
	.dspPosition = GATE_ATTACK_POS,
	.name = "Attack",
	.setterHandler = gate_attack_setter
};

static TParamDescriptor decayParamDesc = {
	.ptr = &currentPreset.paramData.gate.decay,
	.handlerStr = "ng_dc",
	.dspAddress = DSP_ADDRESS_GATE,
	.dspPosition = GATE_DECAY_POS,
	.name = "Decay",
	.setterHandler = gate_decay_setter
};

TGateDesc GateDesc = {
	.on = onParamDesc,
	.threshold = thresholdParamDesc,
	.attack = attackParamDesc,
	.decay = decayParamDesc
};

void gate_on_setter(uint32_t value)
{
	#if CP100FX_DSP3
    setModuleParameter(onParamDesc, {SLOT_GATE,TYPE_GATE,SLOT_ENABLE}, value);
#else
    default_param_setter(onParamDesc, value);
#endif
}

void gate_threshold_setter(uint32_t value)
{
	#if CP100FX_DSP3
    setModuleParameter(thresholdParamDesc, {SLOT_GATE,TYPE_GATE,GATE_THRESHOLD_BYTE}, value);
#else
    default_param_setter(thresholdParamDesc, value);
#endif
}

void gate_attack_setter(uint32_t value)
{
	#if CP100FX_DSP3
    setModuleParameter(attackParamDesc, {SLOT_GATE,TYPE_GATE,GATE_ATTACK_BYTE}, value);
#else
    default_param_setter(attackParamDesc, value);
#endif
}

void gate_decay_setter(uint32_t value)
{
	#if CP100FX_DSP3
    setModuleParameter(decayParamDesc, {SLOT_GATE,TYPE_GATE,GATE_DECAY_BYTE}, value);
#else
    default_param_setter(decayParamDesc, value);
#endif
}

void set_gate_handlers(TTranslator *translate)
{
	translate->AddAccessorHandler(onParamDesc.handlerStr,  gate_on_setter);
	translate->AddAccessorHandler(thresholdParamDesc.handlerStr,  gate_threshold_setter);
	translate->AddAccessorHandler(attackParamDesc.handlerStr,  gate_attack_setter);
	translate->AddAccessorHandler(decayParamDesc.handlerStr,  gate_decay_setter);
}
