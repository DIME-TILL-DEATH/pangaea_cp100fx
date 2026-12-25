#ifndef SHARC_TASK_H_
#define SHARC_TASK_H_

#include "appdefs.h"
#include "module_parameter.h"
#include "sharc.h"
#include "../dsp_control/parameters.h"

#include "preset.h"

class TSharcTask: public TTask
{
public:
    TSharcTask();

    using Result = DspControl::SubmitResult;
    Result setParameter(WireModule module, uint8_t parameter, uint8_t value);
    Result setParameter(WireModule module, uint8_t parameter, uint16_t value);

    // Separate type for callers still targeting the STEREO firmware.
    Result setParameter(dsp_module_address_t module, uint8_t position, uint8_t value);
    Result sendPrimaryData(uint8_t* cabMainData, uint8_t* cabAuxData,
            Preset::TModulesData* modulesData, uint8_t presetNum = 0);

    Result sendCab1Data(uint8_t* cabMainData, uint8_t* cabAuxData, uint8_t presetNum = 0);
    Result sendCab2Data(uint8_t* data, uint8_t presetNum = 0); // 0 - currentPreset

    Result eraseCab1(uint8_t presetNum);
    Result eraseCab2(uint8_t presetNum);
private:
    void Code() override;
    Result submit(const DspControl::Parameter& parameter);
    static constexpr unsigned queueCapacity = 32;

    typedef enum{
        SHARC_IDLE, SHARC_WRITE, SHARC_LEGACY_PARAMETER,
        SHARC_SEND_PRIMARY_DATA,
        SHARC_SEND_CAB1_DATA,
        SHARC_SEND_CAB2_DATA,
        SHARC_ERASE_CAB1,
        SHARC_ERASE_CAB2
    }TCmd;

    typedef struct{
        dsp_module_address_t moduleAddress;
        uint8_t position;  // Legacy STEREO only
        uint8_t data;
    }TLegacyParameterCmd;

    typedef struct{
        uint8_t* cabMainData;
        uint8_t* cabAuxData;
        Preset::TModulesData* modulesData;
        uint8_t presetNum;
    }TDataCmd;

    typedef struct{
        TCmd type;

        union
        {
            DspControl::Parameter parameter;
            TLegacyParameterCmd legacyParameter;
            TDataCmd dataCmd;
        };
    }TSharcCmd;

    TQueue *queue{nullptr};

    Result enqueue(TSharcCmd& cmd);
};

extern TSharcTask *SharcTask;

#endif /* SHARC_TASK_H_ */
