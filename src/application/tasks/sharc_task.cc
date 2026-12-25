#include "sharc_task.h"
#if DSP_SPI_CONTROL
#include "../dsp_control/bus.h"
#include "../dsp_control/service.h"
#include "display_task.h"
#endif
#ifdef __DEV_BOARD__
#include "codec.h"
#endif

#include "preset.h"
#include "system.h"

TSharcTask *SharcTask = nullptr;

TSharcTask::TSharcTask() :
		TTask()
{
}

void TSharcTask::Code()
{
	queue = new TQueue(32, sizeof(TSharcCmd));
	if(!queue) Suspend();
	if(!queue->IsCreated()) Suspend();


#if DSP_SPI_CONTROL
    const bool busReady = DspBus::init();
    TSharcCmd wake;
    while (true) {
        const bool running = CODEC_Service(SHARC_AudioReady());
        DspMaster::Levels levels;
        if (busReady && DspControl::service(running, xTaskGetTickCount(),
                DisplayTask->meterTap(), levels))
            DisplayTask->showLevels(levels.tap, levels.left, levels.right);
        // Mailboxes hold the latest values even if the wake queue fills.
        queue->Receive(&wake, pdMS_TO_TICKS(2) + 1);
    }
#elif defined(__DEV_BOARD__)
	// Keep the command queue alive so existing UI/control code can safely
	// enqueue updates, but do not send any runtime SPI traffic to standalone SHARC.
	TSharcCmd cmd;
	while(1)
	{
		CODEC_Service(SHARC_AudioReady());
		queue->Receive(&cmd, pdMS_TO_TICKS(2) + 1);
	}
#else
//	extern EventGroupHandle_t startEventGroup;
//	xEventGroupSync(startEventGroup, EVENT_BIT_CCTASK_STARTED, EVENT_ALL_TASK_STARTED, portMAX_DELAY);
	System::setStartupValues();

	TSharcCmd cmd;
	while(1)
	{
		queue->Receive(&cmd, portMAX_DELAY);

		switch(cmd.type)
		{
			case SHARC_SET_PARAMETER:
			{
				DSP_SendParameter(cmd.parameterCmd.moduleAddress,
						cmd.parameterCmd.parameterAddress_data, cmd.parameterCmd.data);
				break;
			}
			case SHARC_SEND_PRIMARY_DATA:
			{
				DSP_SendPrimaryData(cmd.dataCmd.cabMainData, cmd.dataCmd.cabAuxData,
										cmd.dataCmd.modulesData, cmd.dataCmd.presetNum);
				break;
			}
			case SHARC_SEND_CAB1_DATA:
			{
				DSP_SendPrimaryData(cmd.dataCmd.cabMainData, cmd.dataCmd.cabAuxData,
						&currentPreset.paramData, cmd.dataCmd.presetNum);
				break;
			}
			case SHARC_SEND_CAB2_DATA:
			{
				DSP_SendCab2Data(cmd.dataCmd.cabMainData, cmd.dataCmd.presetNum);
				break;
			}
			case SHARC_ERASE_CAB1:
			{
				DSP_SendPrimaryData(nullptr, nullptr, &currentPreset.paramData, cmd.dataCmd.presetNum);
				break;
			}
			case SHARC_ERASE_CAB2:
			{
				DSP_SendCab2Data(nullptr, cmd.dataCmd.presetNum);
				break;
			}
		}
	}
#endif
}

void TSharcTask::setParameter(dsp_module_address_t moduleAddress, uint8_t parameterAddress_data, uint8_t data)
{
#if DSP_SPI_CONTROL
    if (moduleAddress == DSP_ADDRESS_MASTER)
        DspControl::requestMaster(parameterAddress_data);
    else if (moduleAddress == DSP_ADDRESS_MASTER_VOLUME_CONTROL)
        DspControl::requestExpression(parameterAddress_data);
    else return;
    if (!queue) return;
#endif
    TSharcCmd cmd = {};
    cmd.type = SHARC_SET_PARAMETER;
	cmd.parameterCmd.moduleAddress = moduleAddress;
	cmd.parameterCmd.parameterAddress_data = parameterAddress_data;  // address OR data
	cmd.parameterCmd.data = data;
	Command(&cmd);
}

void TSharcTask::sendPrimaryData(uint8_t* cabMainData, uint8_t* cabAuxData,
			Preset::TModulesData* modulesData, uint8_t presetNum)
{
	TSharcCmd cmd;
	cmd.type = SHARC_SEND_PRIMARY_DATA;
	cmd.dataCmd.cabMainData = cabMainData;
	cmd.dataCmd.cabAuxData = cabAuxData;
	cmd.dataCmd.modulesData = modulesData;
	cmd.dataCmd.presetNum = presetNum;
	Command(&cmd);
}

void TSharcTask::sendCab1Data(uint8_t* cabMainData, uint8_t* cabAuxData, uint8_t presetNum)
{
	TSharcCmd cmd;
	cmd.type = SHARC_SEND_CAB1_DATA;
	cmd.dataCmd.cabMainData = cabMainData;
	cmd.dataCmd.cabAuxData = cabAuxData;
	cmd.dataCmd.modulesData = nullptr;
	cmd.dataCmd.presetNum = presetNum;
	Command(&cmd);
}

void TSharcTask::sendCab2Data(uint8_t* cabData, uint8_t presetNum) // 0 - currentPreset
{
	TSharcCmd cmd;
	cmd.type = SHARC_SEND_CAB2_DATA;
	cmd.dataCmd.cabMainData = cabData;
	cmd.dataCmd.cabAuxData = nullptr;
	cmd.dataCmd.modulesData = nullptr;
	cmd.dataCmd.presetNum = presetNum;
	Command(&cmd);
}

void TSharcTask::eraseCab1(uint8_t presetNum)
{
	TSharcCmd cmd;
	cmd.type = SHARC_ERASE_CAB1;
	cmd.dataCmd.cabMainData = nullptr;
	cmd.dataCmd.cabAuxData = nullptr;
	cmd.dataCmd.modulesData = nullptr;
	cmd.dataCmd.presetNum = presetNum;
	Command(&cmd);
}

void TSharcTask::eraseCab2(uint8_t presetNum)
{
	TSharcCmd cmd;
	cmd.type = SHARC_ERASE_CAB2;
	cmd.dataCmd.cabMainData = nullptr;
	cmd.dataCmd.cabAuxData = nullptr;
	cmd.dataCmd.modulesData = nullptr;
	cmd.dataCmd.presetNum = presetNum;
	Command(&cmd);
}

