#include "parameter_setter.h"
#include "ir_setters.h"

#include "console_helpers.h"

#include "system.h"
#include "modules.h"
#include "preset.h"

#include "sharc_task.h"
#include "filesystem_task.h"
#ifdef __MONO_MOD__
#include "display_task.h"
#include "ui_task.h"
#endif

static TParamDescriptor onParamDesc = {
	.ptr = &currentPreset.paramData.switches.cab,
	.handlerStr = "ir_on",
	.dspAddress = DSP_ADDRESS_MODULES_ENABLE,
	.dspPosition = ENABLE_CAB,
	.name = "On",
	.setterHandler = ir_on_setter
};

static TParamDescriptor vol1ParamDesc = {
	.ptr = &currentPreset.paramData.cab1.volume,
	.handlerStr = "ir_v1",
	.dspAddress = DSP_ADDRESS_CAB,
	.dspPosition = IR_VOLUME1_POS,
	.name = "Volume",
	.setterHandler = ir_volume1_setter
};


static TParamDescriptor pan1ParamDesc = {
	.ptr = &currentPreset.paramData.cab1.pan,
	.handlerStr = "ir_p1",
	.dspAddress = DSP_ADDRESS_CAB,
	.dspPosition = IR_PAN1_POS,
	.name = "Pan",
	.setterHandler = ir_pan1_setter
};

static TParamDescriptor vol2ParamDesc = {
	.ptr = &currentPreset.paramData.cab2.volume,
	.handlerStr = "ir_v2",
	.dspAddress = DSP_ADDRESS_CAB,
	.dspPosition = IR_VOLUME2_POS,
	.name = "Volume",
	.setterHandler = ir_volume2_setter
};


static TParamDescriptor pan2ParamDesc = {
	.ptr = &currentPreset.paramData.cab2.pan,
	.handlerStr = "ir_p2",
	.dspAddress = DSP_ADDRESS_CAB,
	.dspPosition = IR_PAN2_POS,
	.name = "Pan",
	.setterHandler = ir_pan2_setter
};

static TParamDescriptor dummyDesc = {
	.ptr = nullptr,
	.handlerStr = "",
	.dspAddress = DSP_ADDRESS_CAB,
	.dspPosition = NOT_SEND_POS,
	.name = "",
	.setterHandler = nullptr
};

TIrDesc IrDesc = {
	.on = onParamDesc,
	.vol1 = vol1ParamDesc,
	.pan1 = pan1ParamDesc,
	.vol2 = vol2ParamDesc,
	.pan2 = pan2ParamDesc,
	.dummy = dummyDesc
};

#ifdef __MONO_MOD__
static void paired_set(const TParamDescriptor& desc, uint8_t address, uint32_t value,
                       uint8_t maximum, uint8_t& accepted)
{
    if (value <= maximum &&
        SharcTask->setParameter(WIRE_IR, address, uint8_t(value)) == DspControl::SubmitResult::Queued)
        accepted = uint8_t(value);
    *static_cast<uint8_t*>(desc.ptr) = accepted;
    console_printf("%s\r%02x\n", desc.handlerStr, accepted);
}
static uint8_t acceptedOn = 0, acceptedVolume = IR_MAX, acceptedPan = IR_CENTER;
#endif

void ir_on_setter(uint32_t value)
{
	#ifdef __MONO_MOD__
    paired_set(onParamDesc, IR_ENABLE, value, 1, acceptedOn);
#else
    default_param_setter(onParamDesc, value);
#endif
}

void ir_volume1_setter(uint32_t value)
{
	#ifdef __MONO_MOD__
    paired_set(vol1ParamDesc, IR_VOLUME, value, IR_MAX, acceptedVolume);
#else
    default_param_setter(vol1ParamDesc, value);
#endif
}

void ir_pan1_setter(uint32_t value)
{
	#ifdef __MONO_MOD__
    paired_set(pan1ParamDesc, IR_PAN, value, IR_MAX, acceptedPan);
#else
    default_param_setter(pan1ParamDesc, value);
#endif
}

void ir_volume2_setter(uint32_t value)
{
	default_param_setter(vol2ParamDesc, value);
}

void ir_pan2_setter(uint32_t value)
{
	default_param_setter(pan2ParamDesc, value);
}

void ir_cab_setter(uint32_t value)
{
#ifdef __MONO_MOD__
    // FileSystemTask has already validated and activated the selected image.
    if (value != 0) return;
    const auto& name = FileSystemTask->Object().name;
    kgp_sdk_libc::memcpy(currentPreset.cab1Data, tempCabBuffer, CAB_DATA_SIZE);
    kgp_sdk_libc::memset(currentPreset.cab1Name, 0, CAB_NAME_STRING_SIZE);
    const auto n = name.size() < CAB_NAME_STRING_SIZE - 1 ? name.size() : CAB_NAME_STRING_SIZE - 1;
    kgp_sdk_libc::memcpy(currentPreset.cab1Name, name.c_str(), n);
    currentPreset.cab1NameSize = n;
    acceptedOn = 1;
    currentPreset.paramData.switches.cab = 1;
    ir_on_setter(1);
    console_printf("ir 0 set\r%s\n", name.c_str());
#else

	uint8_t cabNum = value;

	// file preselected in browser
	fs_object_t currentObject = FileSystemTask->Object();

	if(cabNum==0)
	{
		kgp_sdk_libc::memcpy(currentPreset.cab1Data, tempCabBuffer, CAB_DATA_SIZE);

		kgp_sdk_libc::memcpy(&currentPreset.cab1Name, currentObject.name.c_str(), CAB_NAME_STRING_SIZE - 1);
		currentPreset.cab1NameSize = kgp_sdk_libc::strlen((const char*)currentPreset.cab1Name);

#ifdef __MONO_MOD__
		if(System::cab_type != CAB_CONFIG_STEREO)
		{
			kgp_sdk_libc::memcpy(currentPreset.cabAuxData, tempCabBuffer + CAB_DATA_SIZE, CAB_DATA_SIZE);
		}
		SharcTask->sendCab1Data(currentPreset.cab1Data, currentPreset.cabAuxData);
#endif

#ifdef __STEREO_MOD__
		SharcTask->sendCab1Data(currentPreset.cab1Data, nullptr);
#endif

		SharcTask->setParameter(DSP_ADDRESS_CAB, IR_VOLUME1_POS, currentPreset.modulesBuf[IR_VOLUME1]);
	}
	else
	{
		kgp_sdk_libc::memcpy(currentPreset.cab2Data, tempCabBuffer, CAB_DATA_SIZE);
		kgp_sdk_libc::memcpy(&currentPreset.cab2Name, currentObject.name.c_str(), CAB_NAME_STRING_SIZE - 1);
		currentPreset.cab2NameSize = kgp_sdk_libc::strlen((const char*)currentPreset.cab2Name);

		SharcTask->sendCab2Data(currentPreset.cab2Data);
		SharcTask->setParameter(DSP_ADDRESS_CAB, IR_VOLUME2_POS, currentPreset.modulesBuf[IR_VOLUME2]);
	}

	console_printf("ir %d set\r%s\n", cabNum, currentObject.name.c_str());
#endif
}

void ir_cab_restore(uint32_t value)
{
#ifdef __MONO_MOD__
    if (value != 0 && value != 2) return;
    const uint8_t enabled = currentPreset.cab1NameSize ? currentPreset.paramData.switches.cab : 0;
    FileSystemTask->SendCommand(TFsBrowser::bcRestoreImp);
    const auto response = FileSystemTask->GetResponseBlocking();
    ir_volume1_setter(currentPreset.paramData.cab1.volume);
    ir_pan1_setter(currentPreset.paramData.cab1.pan);
    if (response.responseType == TFileSystemTask::rpFileLoaded) {
        ir_on_setter(enabled);
        console_printf("ir %d restore\r\n", unsigned(value));
    } else {
        ir_on_setter(0);
        console_printf("ir %d restore error\r\n", unsigned(value));
        DisplayTask->Clear();
        DisplayTask->StringOut(0, 1, Font::fntSystem, Font::fnsNormal, "IR restore error");
        UITask->Delay(1000);
    }
#else

	uint8_t cabNum = value;

	if(cabNum == 0)
	{
#ifdef __MONO_MOD__
		SharcTask->sendCab1Data(currentPreset.cab1Data, currentPreset.cabAuxData);
#endif
#ifdef __STEREO_MOD__
		SharcTask->sendCab1Data(currentPreset.cab1Data, nullptr);
#endif
		SharcTask->setParameter(DSP_ADDRESS_CAB, IR_VOLUME1_POS, currentPreset.modulesBuf[IR_VOLUME1]);

		if(currentPreset.cab1NameSize == 0)
		{
			currentPreset.paramData.switches.cab = 0;
			SharcTask->setParameter(DSP_ADDRESS_MODULES_ENABLE, ENABLE_CAB, currentPreset.paramData.switches.cab);
		}
	}
	else if(cabNum == 1)
	{
		SharcTask->sendCab2Data(currentPreset.cab2Data);
		SharcTask->setParameter(DSP_ADDRESS_CAB, IR_VOLUME2_POS, currentPreset.modulesBuf[IR_VOLUME2]);
	}
	else
	{
#ifdef __MONO_MOD__
		SharcTask->sendCab1Data(currentPreset.cab1Data, currentPreset.cabAuxData);
#endif
#ifdef __STEREO_MOD__
		SharcTask->sendCab1Data(currentPreset.cab1Data, nullptr);
#endif
		if(currentPreset.cab1NameSize == 0)
		{
			currentPreset.paramData.switches.cab = 0;
			SharcTask->setParameter(DSP_ADDRESS_MODULES_ENABLE, ENABLE_CAB, currentPreset.paramData.switches.cab);
		}
		SharcTask->setParameter(DSP_ADDRESS_CAB, IR_VOLUME1_POS, currentPreset.modulesBuf[IR_VOLUME1]);
		SharcTask->sendCab2Data(currentPreset.cab2Data);
		SharcTask->setParameter(DSP_ADDRESS_CAB, IR_VOLUME2_POS, currentPreset.modulesBuf[IR_VOLUME2]);
	}

	console_printf("ir %d restore\r\n", cabNum);
#endif
}

void set_ir_handlers(TTranslator *translator)
{
	translator->AddAccessorHandler("ir_on", ir_on_setter);

	translator->AddAccessorHandler("ir_v1", ir_volume1_setter);
	translator->AddAccessorHandler("ir_p1", ir_pan1_setter);

#ifndef __MONO_MOD__
	translator->AddAccessorHandler("ir_v2", ir_volume2_setter);
	translator->AddAccessorHandler("ir_p2", ir_pan2_setter);
#endif
}
