#ifndef SHARC_TASK_H_
#define SHARC_TASK_H_

#include "appdefs.h"
#include "module_parameter.h"
#include "sharc.h"
#include "../dsp_control/parameters.h"

#include "preset.h"

#include "../dsp_control/backend.h"
#include "../dsp_control/nam_transfer.h"
#include "../dsp_control/session.h"

class TSharcTask: public TTask, public DspControl::BulkLink
{
public:
	TSharcTask();

#ifdef __DEV_BOARD__
	// Written before the scheduler starts; the result below is published by
	// EVENT_BIT_DSP_STARTUP_DONE and never changed after that event.
	void setBootResult(const char* error) { bootError = error; }
	const char* ldrError() const { return bootError; }
	const char* startupError() const { return bootFailure; }
	unsigned ldrQueued = 0, ldrSize = 0;

	const char* startupDetail() const { return bootDetail; }
#endif
	DspControl::BulkStatus transaction(const DspControl::BulkRequest& request) override;
	bool namLoaded() const;
	bool namEnabled() const;
	int cpuPercent() const;
	int sdramStatus() const; // -1: no report; otherwise CP100FX_SDRAM_*
	uint32_t slotStatus(unsigned slot) const;

	using Result = DspControl::SubmitResult;
	Result selectSlotType(uint8_t slot, uint16_t type, bool enabled);
	Result setParameter(WireModule module, uint8_t parameter, uint8_t value);
	Result setParameter(WireModule module, uint8_t parameter, uint16_t value);

	// Legacy descriptor addresses: STEREO forwards unchanged; paired builds
	// explicitly translate only implemented modules/parameters.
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

	typedef enum
	{
		SHARC_IDLE, SHARC_WRITE,
#if CP100FX_DSP3
		SHARC_BULK, SHARC_SELECT_TYPE,
#endif
		SHARC_LEGACY_PARAMETER,
		SHARC_SEND_PRIMARY_DATA,
		SHARC_SEND_CAB1_DATA,
		SHARC_SEND_CAB2_DATA,
		SHARC_ERASE_CAB1,
		SHARC_ERASE_CAB2
	} TCmd;

	typedef struct
	{
		dsp_module_address_t moduleAddress;
		uint8_t position;  // Legacy STEREO only
		uint8_t data;
	} TLegacyParameterCmd;

	typedef struct
	{
		uint8_t* cabMainData;
		uint8_t* cabAuxData;
		Preset::TModulesData* modulesData;
		uint8_t presetNum;
	} TDataCmd;

	typedef struct
	{
		TCmd type;

		union
		{
			DspControl::Parameter parameter;
#if CP100FX_DSP3
			struct
			{
				uint8_t slot;
				uint16_t type;
				bool enabled;
			} selection;
#endif
			TLegacyParameterCmd legacyParameter;
			TDataCmd dataCmd;
		};
	} TSharcCmd;

	TQueue *queue{nullptr};

#if CP100FX_DSP3
	DspControl::Session session;

	void serviceConnection(bool busReady);
#ifdef __DEV_BOARD__
	const char* bootError = nullptr;
	const char* bootFailure = nullptr;
	bool startupFinished = false;
	const char* bootDetail = nullptr;

	void finishStartup(const char* error);
#endif
	void dispatch(const TSharcCmd& cmd);

	// FileSystemTask is the only producer and waits for the reply before reuse.
	DspControl::BulkRequest bulkRequest;
	TQueue *bulkReplies{nullptr};
#endif

	Result enqueue(TSharcCmd& cmd);
};

extern TSharcTask *SharcTask;

#endif /* SHARC_TASK_H_ */
