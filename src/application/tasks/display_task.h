#ifndef __DISPLAY_TASK_H__
#define __DISPLAY_TASK_H__

#include "appdefs.h"

#include "bitmaps.h"
#include "font.h"

#define FILE_NAME_LENGTH 64

class TDisplayTask: public TTask
{
public:
	TDisplayTask();

	void SetIndicator(TIndicatorType indicatorType, dsp_indicator_source_t indicatorSource, uint8_t* indicatorParPtr = nullptr);
#ifndef __DEV_BOARD__
    void VolIndRoutine(int32_t indLValue, int32_t indRValue);
#else
    uint8_t meterTap() const { return m_meterTap; }
    void showLevels(uint8_t tap, uint16_t left, uint16_t right);
#endif

	typedef struct
	{
		uint8_t x;
		uint8_t y;
	}TPos;

	typedef enum
	{
		dcClear = 0,
		dcClearString,
		dcSymbolOut,
		dcStringOut,
		dcEffectIcon,
		dcCheckBox,
		dcEqInit,
		dcEqFilter,
		dcEqParam,
		dcEqResponse,
		dcEqInd,
		dcParamInd,
		dcParamIndTransparent,
		dcParamIndNum,
		dcParamIndNote,
		dcParamIndPan,
		dcParamIndMix,
		dcDelayTimeInd,
		dcVolInd,
		dcFswInd,
		dcPresetInd,
		dcTunerInit,
//		dcTunerRefFreq,
		dcTunerDraw,
		dcIconAndArrows,
		dcArrow,
		dcCount,
		ioWritePot,
		ioWriteLed
	}TCommand;

	typedef struct
	{
		TPos pos;
		Font::TFontStruct font;
		uint8_t count;
	}TClearStringParams;

	typedef struct
	{
		TPos pos;
		Font::TFontStruct font;
		uint8_t symbol;
	}TSymbolOutParams;

	typedef struct
	{
		TPos pos;
		Font::TFontStruct font;
		uint8_t string[FILE_NAME_LENGTH];
	}TStringOutParams;

	typedef struct
	{
		TPos pos;
		uint32_t data;
	}TParamIndParam;

	typedef struct
	{
		uint8_t prog;
		uint8_t filled;
	}TPresetIndParam;

	typedef struct
	{
		uint8_t num;
		uint8_t pressState;
		uint8_t holdState;
	}TFswIndParam;

	typedef struct
	{
		TPos pos;
		uint8_t *adr;
		uint8_t cur;
	}TEffectIconParam;

	typedef struct
	{
		TPos pos;
		uint8_t checked;
	}TCheckBoxParam;

	typedef struct
	{
		TPos pos;
		uint8_t data;
		uint8_t cur;
	}TEqIndParam;

	typedef struct
	{
		TPos pos;
		int16_t num;
		uint8_t type;
		uint8_t band;
	}TEqQParam;

	typedef struct
	{
		float num;
		uint8_t type;
	}TEqFilterParam;

	typedef struct
	{
		icon_t num;
		strelka_t str;
	}TIconAndArrowParam;

	typedef struct
	{
		TPos pos;
		uint8_t dir;
	}TArrowParam;

	typedef struct
	{
//		float refFreq;
		uint8_t arrowPos;
		const char* noteName;
	}TTunerParam;

	typedef struct
	{
		TPos pos;
		uint32_t leftData;
		uint32_t rightData;
#ifdef __DEV_BOARD__
        uint8_t tap;
#endif
	}TIndParam;

	typedef struct
	{
		TCommand cmd;
		union
		{
			TClearStringParams ClearStringParams;
			TSymbolOutParams SymbolOutParams;
			TStringOutParams StringOutParams;
			TPresetIndParam PresetIndParam;
			TEffectIconParam EffectIconParam;
			TCheckBoxParam CheckBoxparam;
			TEqIndParam EqIndParam;
			TEqQParam EqQParam;
			TEqFilterParam EqFilterParam;
			TParamIndParam ParamIndParam;
			TFswIndParam FswIndParam;
			TArrowParam ArrowParam;
			TIconAndArrowParam IconAndArrowParam;
			TTunerParam TunerParam;
			TIndParam IndParam;
		};
	}TDisplayCmd;

	void Clear();
	void ClearString(uint8_t x, uint8_t y, Font::TFontName name, uint8_t count);

	void SymbolOut(uint8_t x, uint8_t y, Font::TFontName name, Font::TFontState curs, uint8_t symbol);

	void StringOut(uint8_t x, uint8_t y, Font::TFontName name, Font::TFontState curs, uint8_t *string);
	void StringOut(uint8_t x, uint8_t y, Font::TFontName name, Font::TFontState curs, const uint8_t *string);
	void StringOut(uint8_t x, uint8_t y, Font::TFontName name, Font::TFontState curs, const char *string);

	void EffectIcon(uint8_t x, uint8_t y, uint8_t *adr, uint8_t cur);

	void EqInit(void);
	void EqInd(uint8_t x, uint8_t y, uint8_t data, uint8_t cur);
	void EqFreq(uint8_t x, uint8_t y, int16_t val, uint8_t band);
	void EqQ(uint8_t x, uint8_t y, int16_t val, uint8_t band);
	void EqFilter(float num, uint8_t type);
	void EqResponse();

	void CheckBox(uint8_t x, uint8_t y, uint8_t checked);

	void ParamInd(uint8_t x, uint8_t y, uint8_t data);
	void ParamIndTransparent(uint8_t x, uint8_t y , uint8_t data);
	void ParamIndNum(uint8_t x, uint8_t y, uint16_t data);
	void ParamIndNote(uint8_t x, uint8_t y, uint16_t data);
	void ParamIndPan(uint8_t x, uint8_t y, uint8_t data);
	void ParamIndMix(uint8_t x, uint8_t y, uint8_t data);
	void DelayTimeInd(uint8_t x, uint8_t y, uint32_t data);

	void PresetInd(uint8_t prog, bool filled = true);
	void FswInd(uint8_t num, uint8_t pressState, uint8_t holdDualState);

	void IconAndArrows(icon_t num, strelka_t strel);

	void TunerInit();
	void TunerDraw(uint8_t arrowPos, const char* noteName);

	void Arrow(uint8_t x, uint8_t y, uint32_t dir);

	// pot and setereo LED using same pins with display. Concurecy acces from different thread
	void PotWrite(){
		TDisplayCmd cmd;
		cmd.cmd = ioWritePot;
		Command(&cmd);
	};

	void LedWrite(){
		TDisplayCmd cmd;
		cmd.cmd = ioWriteLed;
		Command(&cmd);
	};
private:
	TQueue *queue{nullptr};
#ifdef __DEV_BOARD__
    volatile uint8_t m_meterTap{0xff};
#endif

	TIndicatorType m_indicatorType{VOL_INDICATOR_OFF};
	uint8_t* m_indPar_ptr{nullptr};
	uint16_t m_indRefreshCounter;
	uint32_t m_indLPeakValue{0};
	uint32_t m_indRPeakValue{0};

	void Code() override;
	TQueue::TQueueSendResult Command(TDisplayCmd *cmd)
	{
		if(cortex_isr_num())
		{
			BaseType_t HigherPriorityTaskWoken;
			TQueue::TQueueSendResult result;
			result = queue->SendToBackFromISR(cmd, &HigherPriorityTaskWoken);
			if(HigherPriorityTaskWoken)
				TScheduler::Yeld();
			return result;
		}
		else
		{
			// ИСПРАВЛЕНО: Добавлен таймаут вместо portMAX_DELAY чтобы избежать бесконечного зависания
			// Если очередь переполнена, вернется ошибка вместо deadlock'а
			return queue->SendToBack(cmd, 100);  // таймаут 100мс
		}
	}
};

extern TDisplayTask *DisplayTask;

#endif /* __DISPLAY_H__ */
