#include "sharc_task.h"
#ifdef __MONO_MOD__
#include "../dsp_control/bus.h"
#ifdef __DEV_BOARD__
#include "../dsp_control/frame.h"
#endif
#include "display_task.h"
#endif

#include "preset.h"
#include "system.h"
#ifdef __MONO_MOD__
#include "modules.h"
#include "../accessors/gate_setters.h"
#endif

TSharcTask *SharcTask = nullptr;

TSharcTask::TSharcTask() :
        TTask()
{
}

#ifdef __MONO_MOD__
DspControl::BulkStatus TSharcTask::transaction(const DspControl::BulkRequest& request)
{
    if (!bulkReplies || !bulkReplies->IsCreated()) return {};
    // Keep the 96-byte payload out of every scalar queue entry.
    bulkRequest = request;
    TSharcCmd cmd = {};
    cmd.type = SHARC_BULK;
    if (enqueue(cmd) != Result::Queued) return {};
    DspControl::BulkStatus result = {};
    bulkReplies->Receive(&result, portMAX_DELAY);
    return result;
}

#ifdef __DEV_BOARD__
void TSharcTask::finishStartup(const char* error)
{
    if (startupFinished) return;
    bootFailure = error;
    startupFinished = true;
    extern EventGroupHandle_t startEventGroup;
    xEventGroupSetBits(startEventGroup, EVENT_BIT_DSP_STARTUP_DONE);
}
#endif

void TSharcTask::serviceConnection(bool busReady)
{
    DspControl::Levels levels;
    const uint32_t now = xTaskGetTickCount() * portTICK_PERIOD_MS;
    if (session.service(busReady && DspBus::audioReady(), now, DisplayTask->meterTap(), levels))
        DisplayTask->showLevels(levels.tap, levels.left, levels.right);
}

void TSharcTask::dispatch(const TSharcCmd& cmd)
{
    switch (cmd.type) {
    case SHARC_WRITE:
        session.write(cmd.parameter, xTaskGetTickCount() * portTICK_PERIOD_MS);
        break;
    case SHARC_BULK: {
        DspControl::BulkStatus reply = {};
        if (session.online) reply = DspControl::exchangeBulk(bulkRequest);
        session.bulkResult(bulkRequest, reply);
        bulkReplies->SendToBack(&reply, 0);
        break;
    }
    default:
        break;
    }
}
#endif

void TSharcTask::Code()
{
    queue = new TQueue(queueCapacity, sizeof(TSharcCmd));
#ifdef __MONO_MOD__
    bulkReplies = new TQueue(1, sizeof(DspControl::BulkStatus));
    extern EventGroupHandle_t startEventGroup;
    xEventGroupSync(startEventGroup, EVENT_BIT_SHARCTASK_STARTED, EVENT_ALL_TASK_STARTED, portMAX_DELAY);
#endif
    if (!queue || !queue->IsCreated()) {
#ifdef __DEV_BOARD__
        finishStartup(bootError ? bootError : "DSP queue error");
#endif
        Suspend();
        return;
    }

#ifdef __MONO_MOD__
    const bool busReady = DspBus::init();
#ifdef __DEV_BOARD__
    if (bootError) finishStartup(bootError);
    else if (!busReady) finishStartup("SPI init error");
    else if (!bulkReplies || !bulkReplies->IsCreated()) finishStartup("DSP bulk queue error");
    const TickType_t startupSince = xTaskGetTickCount();
#endif
    const TickType_t serviceInterval = pdMS_TO_TICKS(2) + 1;
    while (true) {
        TSharcCmd cmd = {};
        queue->Receive(&cmd, serviceInterval);
#ifdef __DEV_BOARD__
        const uint32_t errorsBefore = session.errors;
#endif
        serviceConnection(busReady);
#ifdef __DEV_BOARD__
        if (!startupFinished) {
            if (session.startupFailure) {
                if (session.errors != errorsBefore)
                    bootDetail = DspFrame::lastError();
                finishStartup(session.startupFailure);
            } else if (session.online) {
                finishStartup(nullptr);
            } else if (xTaskGetTickCount() - startupSince >= pdMS_TO_TICKS(1000)) {
                finishStartup(session.startupTimeout());
            }
        }
#endif
        if (cmd.type != SHARC_IDLE) dispatch(cmd);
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
    if (parameter.module != WIRE_MASTER) return Result::Unsupported;
    const auto address = parameter.address == WIRE_LEVEL
        ? DSP_ADDRESS_MASTER : DSP_ADDRESS_MASTER_VOLUME_CONTROL;
    return setParameter(address, uint8_t(parameter.value), 0);
#endif
}

TSharcTask::Result TSharcTask::setParameter(dsp_module_address_t module, uint8_t position, uint8_t value)
{
#ifdef __MONO_MOD__
    // Compatibility boundary: existing accessors/descriptors keep legacy IDs.
    // Translate only supported fields, never forward a legacy address as-is.
    if (module == DSP_ADDRESS_MODULES_ENABLE && position == ENABLE_GATE)
        return setParameter(WIRE_GATE, GATE_ENABLE, value);
    if (module == DSP_ADDRESS_GATE) {
        switch (position) {
        case GATE_THRESHOLD_POS: return setParameter(WIRE_GATE, GATE_THRESHOLD_BYTE, value);
        case GATE_ATTACK_POS: return setParameter(WIRE_GATE, GATE_ATTACK_BYTE, value);
        case GATE_DECAY_POS: return setParameter(WIRE_GATE, GATE_DECAY_BYTE, value);
        default: return Result::Unsupported;
        }
    }
    return Result::Unsupported;
#else
    TSharcCmd cmd = {};
    cmd.type = SHARC_LEGACY_PARAMETER;
    cmd.legacyParameter = {module, position, value};
    return enqueue(cmd);
#endif
}

TSharcTask::Result TSharcTask::enqueue(TSharcCmd& cmd)
{
#ifdef __MONO_MOD__
    // Legacy module IDs overlap the paired namespace. Never forward them by number.
    if (cmd.type != SHARC_WRITE && cmd.type != SHARC_BULK) return Result::Unsupported;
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

