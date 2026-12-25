#include "sharc_task.h"
#ifdef __MONO_MOD__
#include "../dsp_control/bus.h"
#include "../dsp_control/session.h"
#include "display_task.h"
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
    queue = new TQueue(queueCapacity, sizeof(TSharcCmd));
    if (!queue || !queue->IsCreated()) {
        Suspend();
        return;
    }

#ifdef __MONO_MOD__
    const bool busReady = DspBus::init();
    static DspControl::Session session;
    while (true) {
        TSharcCmd cmd = {};
        queue->Receive(&cmd, pdMS_TO_TICKS(2) + 1);
        // Keep only the newest setting per parameter. Bound the work per poll.
        for (unsigned count = 0; cmd.type == SHARC_WRITE; ++count) {
            session.accept(cmd.parameter);
            if (count + 1 == queueCapacity || !queue->MessagesWaiting()) break;
            queue->Receive(&cmd, 0);
        }
        DspControl::Levels levels;
        if (session.service(busReady && DspBus::audioReady(),
                            xTaskGetTickCount() * portTICK_PERIOD_MS, DisplayTask->meterTap(), levels))
            DisplayTask->showLevels(levels.tap, levels.left, levels.right);
    }
#else
    System::setStartupValues();

    TSharcCmd cmd;
    while(1)
    {
        queue->Receive(&cmd, portMAX_DELAY);

        switch(cmd.type)
        {
            case SHARC_IDLE:
            case SHARC_WRITE:
                break;
            case SHARC_LEGACY_PARAMETER:
            {
                DSP_SendParameter(cmd.legacyParameter.moduleAddress,
                        cmd.legacyParameter.position, cmd.legacyParameter.data);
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

TSharcTask::Result TSharcTask::setParameter(WireModule module, uint8_t parameter, uint8_t value)
{
    return submit({module, parameter, DspControl::Width::U8, value});
}

TSharcTask::Result TSharcTask::setParameter(WireModule module, uint8_t parameter, uint16_t value)
{
    return submit({module, parameter, DspControl::Width::U16, value});
}

TSharcTask::Result TSharcTask::submit(const DspControl::Parameter& parameter)
{
    const Result result = DspControl::validate(parameter);
    if (result != Result::Valid) return result;
#ifdef __MONO_MOD__
    TSharcCmd cmd = {};
    cmd.type = SHARC_WRITE;
    cmd.parameter = parameter;
    return enqueue(cmd);
#else
    const auto address = parameter.address == WIRE_LEVEL
        ? DSP_ADDRESS_MASTER : DSP_ADDRESS_MASTER_VOLUME_CONTROL;
    return setParameter(address, uint8_t(parameter.value), 0);
#endif
}

TSharcTask::Result TSharcTask::setParameter(dsp_module_address_t module, uint8_t position, uint8_t value)
{
    TSharcCmd cmd = {};
    cmd.type = SHARC_LEGACY_PARAMETER;
    cmd.legacyParameter = {module, position, value};
    return enqueue(cmd);
}

TSharcTask::Result TSharcTask::enqueue(TSharcCmd& cmd)
{
#ifdef __MONO_MOD__
    // Legacy module IDs overlap the paired namespace. Never forward them by number.
    if (cmd.type != SHARC_WRITE) return Result::Unsupported;
#endif
    if (!queue || !queue->IsCreated()) return Result::NotReady;
    TQueue::TQueueSendResult result;
    if (cortex_isr_num()) {
        BaseType_t wake = pdFALSE;
        result = queue->SendToBackFromISR(&cmd, &wake);
        if (wake) TScheduler::Yeld();
    } else {
        result = queue->SendToBack(&cmd, 0);
    }
    return result == TQueue::qsrPass ? Result::Queued : Result::QueueFull;
}

TSharcTask::Result TSharcTask::sendPrimaryData(uint8_t* cabMainData, uint8_t* cabAuxData,
            Preset::TModulesData* modulesData, uint8_t presetNum)
{
    TSharcCmd cmd = {};
    cmd.type = SHARC_SEND_PRIMARY_DATA;
    cmd.dataCmd.cabMainData = cabMainData;
    cmd.dataCmd.cabAuxData = cabAuxData;
    cmd.dataCmd.modulesData = modulesData;
    cmd.dataCmd.presetNum = presetNum;
    return enqueue(cmd);
}

TSharcTask::Result TSharcTask::sendCab1Data(uint8_t* cabMainData, uint8_t* cabAuxData, uint8_t presetNum)
{
    TSharcCmd cmd = {};
    cmd.type = SHARC_SEND_CAB1_DATA;
    cmd.dataCmd.cabMainData = cabMainData;
    cmd.dataCmd.cabAuxData = cabAuxData;
    cmd.dataCmd.modulesData = nullptr;
    cmd.dataCmd.presetNum = presetNum;
    return enqueue(cmd);
}

TSharcTask::Result TSharcTask::sendCab2Data(uint8_t* cabData, uint8_t presetNum) // 0 - currentPreset
{
    TSharcCmd cmd = {};
    cmd.type = SHARC_SEND_CAB2_DATA;
    cmd.dataCmd.cabMainData = cabData;
    cmd.dataCmd.cabAuxData = nullptr;
    cmd.dataCmd.modulesData = nullptr;
    cmd.dataCmd.presetNum = presetNum;
    return enqueue(cmd);
}

TSharcTask::Result TSharcTask::eraseCab1(uint8_t presetNum)
{
    TSharcCmd cmd = {};
    cmd.type = SHARC_ERASE_CAB1;
    cmd.dataCmd.cabMainData = nullptr;
    cmd.dataCmd.cabAuxData = nullptr;
    cmd.dataCmd.modulesData = nullptr;
    cmd.dataCmd.presetNum = presetNum;
    return enqueue(cmd);
}

TSharcTask::Result TSharcTask::eraseCab2(uint8_t presetNum)
{
    TSharcCmd cmd = {};
    cmd.type = SHARC_ERASE_CAB2;
    cmd.dataCmd.cabMainData = nullptr;
    cmd.dataCmd.cabAuxData = nullptr;
    cmd.dataCmd.modulesData = nullptr;
    cmd.dataCmd.presetNum = presetNum;
    return enqueue(cmd);
}

