#include <eeprom.h>
#include "system.h"
#include "controller.h"
#include "preset.h"
#include "modules.h"

#include "ff.h"
#include "storage.h"

namespace {
// A complete FAT transaction must finish before USB can claim DataFlash.
// This also works for the legacy TIM7 save ISR without an RTOS mutex.
class FlashAccess {
    bool acquired;
public:
    FlashAccess() : acquired(storage_app_enter()) {}
    ~FlashAccess() { if (acquired) storage_app_leave(); }
    explicit operator bool() const { return acquired; }
};
}

#ifdef __DEV_BOARD__
static bool settingsAvailable;
#endif

void EEPROM_Start()
{
    FlashAccess access;
    if (!access) return;

	DIR dir;
	FATFS fs;
	FIL file;
	UINT file_size;
	FRESULT res;

#ifdef __DEV_BOARD__
    kgp_sdk_libc::memset(sys_para, 0, 512);
#endif
	sys_para[System::PHONES_VOLUME] = 127;
	sys_para[System::MASTER_VOLUME] = 127;
	sys_para[System::TUNER_EXTERNAL] = 0x81;
	sys_para[System::EXPR_TYPE] = 1;
	sys_para[System::EXPR_CAL_MAX_HI] = 0xFF;
	sys_para[System::EXPR_CAL_MAX_LO] = 0x0F;

#ifdef __DEV_BOARD__
    // PN_EB_V1A calls out AT45DB641. A failed mount after correcting F_SEL
    // must not format an unknown flash layout. Keep RAM defaults instead.
    settingsAvailable = f_mount(&fs, "1:", 1) == FR_OK;
    if (!settingsAvailable) {
        f_mount(0, "1:", 0);
        return;
    }
#else
	if(f_mount(&fs, "1:", 1)!=FR_OK)
	{
		f_mkfs("1:", 0, 0);
		f_setlabel("PANGEA");
		f_mount(&fs, "1:", 1);
	}
#endif

	res = f_opendir(&dir, "1:PRESETS");
	if(res==FR_OK)
		f_closedir(&dir);
	else
		f_mkdir("1:PRESETS");

	res = f_open(&file, "1:system.pan", FA_READ|FA_WRITE|FA_OPEN_ALWAYS);
	if(f_size(&file) == 0)
	{
		f_write(&file, sys_para, 512, &file_size);
	}
	else
	{
		f_read(&file, sys_para, 512, &file_size);
	}
	f_close(&file);
	f_mount(0, "1:", 0);

	if(!sys_para[System::MIDI_PC_IND])
	{
		for(uint8_t i = 0; i<128; i++)
		{
			if(i<99)
				sys_para[System::MIDI_MAP_START + i] = i;
			else
				sys_para[System::MIDI_MAP_START + 1] = i-99;
		}
		sys_para[System::MIDI_PC_IND] = 1;
		EEPROM_SaveSystemData();
	}

	System::cab_type = sys_para[System::CAB_SIM_CONFIG];
}

void EEPROM_SaveSystemData(void)
{
    FlashAccess access;
    if (!access) return;

#ifdef __DEV_BOARD__
    if (!settingsAvailable) return;
#endif
	// Значения поумолчанию чтобы не решать квадратное уравнение
	// mstEqMidFreq = (mas_eq_fr * (20.0f/20000.0f) + 1) * mas_eq_fr;
	sys_para[System::MASTER_EQ_FREQ_VAL_LO] = 2;
	sys_para[System::MASTER_EQ_FREQ_VAL_HI] = 0x6a;

	sys_para[System::MASTER_EQ_FREQ_LO] = (mstEqMidFreq>>8) & 0xF;
	sys_para[System::MASTER_EQ_FREQ_HI] = mstEqMidFreq & 0xF;

	FATFS fs;
	FIL file;
	UINT f_size;
	f_mount(&fs, "1:", 1);
	f_open(&file, "1:system.pan", FA_WRITE);
	f_write(&file, sys_para, 512, &f_size);
	f_close(&file);
	f_mount(0, "1:", 0);
}

void EEPROM_DelayedSaveSystemData()
{
    if (storage_is_exported()) return;

	TIM_ClearFlag(TIM7, TIM_FLAG_Update);
	TIM_SetCounter(TIM7, 0);
	TIM_ITConfig(TIM7, TIM_IT_Update, ENABLE);
	TIM_Cmd(TIM7, ENABLE);
}

bool EEPROM_LoadPreset(uint8_t numPreset, Preset::TPresetData* loadPreset)
{
    FlashAccess access;
    if (!access) return false;

	char fna[_MAX_LFN];
	FRESULT fs_res;
	FATFS fs;
	FIL file;
	UINT f_size;

	kgp_sdk_libc::memset(loadPreset, 0, sizeof(Preset::TPresetData));

	numPreset++;
	if(numPreset<10)
		ksprintf(fna, "1:PRESETS/0%d_preset.pan", (uint32_t)numPreset);
	else
		ksprintf(fna, "1:PRESETS/%d_preset.pan", (uint32_t)numPreset);

	f_mount(&fs, "1:", 1);
	fs_res = f_open(&file, fna, FA_READ);
	if(fs_res==FR_OK)
	{
		f_read(&file, loadPreset, sizeof(Preset::TPresetData), &f_size);
		f_close(&file);

#ifdef __STEREO_MOD__
		loadPreset->paramData.reverb_type = 0;
#endif
		return true;
	}
	else return false;
}

bool EEPROM_LoadPresetBrief(uint8_t presetNum, Preset::TPresetBrief* presetData)
{
    FlashAccess access;
    if (!access) return false;

	char fna[_MAX_LFN];
	FRESULT fs_res;
	FATFS fs;
	FIL file;
	UINT f_size;

	kgp_sdk_libc::memset(presetData, 0, sizeof(Preset::TPresetBrief));

	presetNum++;
	if(presetNum<10)
		ksprintf(fna, "1:PRESETS/0%d_preset.pan", (uint32_t)presetNum);
	else
		ksprintf(fna, "1:PRESETS/%d_preset.pan", (uint32_t)presetNum);

	f_mount(&fs, "1:", 1);
	fs_res = f_open(&file, fna, FA_READ);
	if(fs_res==FR_OK)
	{
		f_read(&file, presetData, 15 + 15 + sizeof(Preset::TModulesData), &f_size);

		f_lseek(&file, CAB1_NAME_OFFSET);
		f_read(&file, presetData->cab1Name, CAB_NAME_STRING_SIZE, &f_size);

		f_lseek(&file, f_tell(&file) + CAB_DATA_SIZE);
		f_read(&file, presetData->cab2Name, CAB_NAME_STRING_SIZE, &f_size);
		f_close(&file);
		return true;
	}
	else
	{
		kgp_sdk_libc::memcpy(presetData->name, "Preset", 6);
		kgp_sdk_libc::memcpy(presetData->comment, "Comment", 7);
		return false;
	}
}

bool EEPROM_LoadPresetHeader(uint8_t presetNum, Preset::TPresetHeader* presetData)
{
    FlashAccess access;
    if (!access) return false;

	char fna[_MAX_LFN];
	FRESULT fs_res;
	FATFS fs;
	FIL file;
	UINT f_size;

	kgp_sdk_libc::memset(presetData, 0, sizeof(Preset::TPresetHeader));

	presetNum++;
	if(presetNum<10)
		ksprintf(fna, "1:PRESETS/0%d_preset.pan", (uint32_t)presetNum);
	else
		ksprintf(fna, "1:PRESETS/%d_preset.pan", (uint32_t)presetNum);

	f_mount(&fs, "1:", 1);
	fs_res = f_open(&file, fna, FA_READ);
	if(fs_res==FR_OK)
	{
		f_read(&file, presetData, sizeof(Preset::TPresetHeader), &f_size);
		f_close(&file);
		return true;
	}
	else return false;
}

bool EEPROM_LoadCabData(uint8_t presetNum, uint8_t* buf, uint8_t* cab1Name, uint8_t* cab2Name)
{
    FlashAccess access;
    if (!access) return false;

	char fna[_MAX_LFN];
	FRESULT fs_res;
	FATFS fs;
	FIL file;
	UINT f_size;

	kgp_sdk_libc::memset(buf, 0, CAB_DATA_SIZE * 2);

	presetNum++;
	if(presetNum<10)
		ksprintf(fna, "1:PRESETS/0%d_preset.pan", (uint32_t)presetNum);
	else
		ksprintf(fna, "1:PRESETS/%d_preset.pan", (uint32_t)presetNum);

	f_mount(&fs, "1:", 1);
	fs_res = f_open(&file, fna, FA_READ);
	if(fs_res==FR_OK)
	{
		f_lseek(&file, CAB1_DATA_OFFSET);
		f_read(&file, &buf[0], CAB_DATA_SIZE, &f_size);

		f_lseek(&file, CAB1_NAME_OFFSET);
		f_read(&file, cab1Name, CAB_NAME_STRING_SIZE, &f_size);

#ifdef __MONO_MOD__
		if(System::cab_type == CAB_CONFIG_STEREO)
		{
			f_lseek(&file, CAB2_DATA_OFFSET);
			f_read(&file, &buf[CAB_DATA_SIZE], CAB_DATA_SIZE, &f_size);

			f_lseek(&file, CAB2_NAME_OFFSET);
			f_read(&file, cab2Name, CAB_NAME_STRING_SIZE, &f_size);
		}
		else
		{
			f_lseek(&file, CAB1_AUX_DATA_OFFSET);
			f_read(&file, &buf[CAB_DATA_SIZE], CAB_DATA_SIZE, &f_size);
		}
#endif

#ifdef __STEREO_MOD__
		f_lseek(&file, CAB2_DATA_OFFSET);
		f_read(&file, &buf[CAB_DATA_SIZE], CAB_DATA_SIZE, &f_size);
#endif
		f_close(&file);
		return true;
	}
	else return false;
}

void EEPROM_SavePreset(uint8_t numPreset, Preset::TPresetData* savePreset)
{
    FlashAccess access;
    if (!access) return;

	char fna[_MAX_LFN];
	FATFS fs;
	FIL file;
	UINT f_size;

	numPreset++;
	if(numPreset<10)
		ksprintf(fna, "1:PRESETS/0%d_preset.pan", (uint32_t)numPreset);
	else
		ksprintf(fna, "1:PRESETS/%d_preset.pan", (uint32_t)numPreset);

	f_mount(&fs, "1:", 1);
	f_open(&file, fna, FA_READ|FA_WRITE|FA_OPEN_ALWAYS);

	savePreset->paramData.delay_time = savePreset->delayTime; // actual data
	f_write(&file, savePreset, sizeof(Preset::TPresetData), &f_size);

	f_close(&file);
	f_mount(0, "1:", 0);
}

void EEPROM_SavePresetHeader(uint8_t numPreset, Preset::TPresetHeader* presetData)
{
    FlashAccess access;
    if (!access) return;

	char fna[_MAX_LFN];
	FATFS fs;
	FIL file;
	UINT f_size;

	numPreset++;
	if(numPreset<10)
		ksprintf(fna, "1:PRESETS/0%d_preset.pan", (uint32_t)numPreset);
	else
		ksprintf(fna, "1:PRESETS/%d_preset.pan", (uint32_t)numPreset);

	f_mount(&fs, "1:", 1);
	f_open(&file, fna, FA_READ|FA_WRITE|FA_OPEN_ALWAYS);

	presetData->paramData.delay_time = presetData->delayTime; // actual data
	f_write(&file, presetData, sizeof(Preset::TPresetHeader), &f_size);

	f_close(&file);
	f_mount(0, "1:", 0);
}

void EEPROM_SaveCabData(uint8_t presetNum, uint8_t* cabData, uint8_t* cab1Name, uint8_t* cab2Name)
{
    FlashAccess access;
    if (!access) return;

	if(!cabData) return;

	char fna[_MAX_LFN];
	FRESULT fs_res;
	FATFS fs;
	FIL file;
	UINT f_size;

	presetNum++;
	if(presetNum<10)
		ksprintf(fna, "1:PRESETS/0%d_preset.pan", (uint32_t)presetNum);
	else
		ksprintf(fna, "1:PRESETS/%d_preset.pan", (uint32_t)presetNum);

	f_mount(&fs, "1:", 1);
	fs_res = f_open(&file, fna, FA_OPEN_ALWAYS | FA_WRITE);
	if(fs_res==FR_OK)
	{
#ifdef __MONO_MOD__
		f_lseek(&file, CAB1_DATA_OFFSET);
		f_write(&file, &cabData[0], CAB_DATA_SIZE, &f_size);

		f_lseek(&file, CAB1_NAME_OFFSET);
		f_write(&file, cab1Name, CAB_NAME_STRING_SIZE, &f_size);

		if(System::cab_type == CAB_CONFIG_STEREO)
		{
			f_lseek(&file, CAB2_DATA_OFFSET);
			f_write(&file, &cabData[CAB_DATA_SIZE], CAB_DATA_SIZE, &f_size);

			f_lseek(&file, CAB2_NAME_OFFSET);
			f_write(&file, cab1Name, CAB_NAME_STRING_SIZE, &f_size);
		}
		else
		{
			f_lseek(&file, CAB1_AUX_DATA_OFFSET);
			f_write(&file, &cabData[CAB_DATA_SIZE], CAB_DATA_SIZE, &f_size);
		}
#endif

#ifdef __STEREO_MOD__
		f_lseek(&file, CAB1_DATA_OFFSET);
		f_write(&file, &cabData[0], CAB_DATA_SIZE, &f_size);

		f_lseek(&file, CAB1_NAME_OFFSET);
		f_write(&file, cab1Name, CAB_NAME_STRING_SIZE, &f_size);

		f_lseek(&file, CAB2_DATA_OFFSET);
		f_write(&file, &cabData[CAB_DATA_SIZE], CAB_DATA_SIZE, &f_size);

		f_lseek(&file, CAB2_NAME_OFFSET);
		f_write(&file, cab1Name, CAB_NAME_STRING_SIZE, &f_size);
#endif

		f_close(&file);
	}
}

void EEPROM_ErasePreset(uint8_t presetNum)
{
    FlashAccess access;
    if (!access) return;

	presetNum++;
	FATFS fs;

	f_mount(&fs, "1:", 1);
	char fna[_MAX_LFN];
	if(presetNum<10)
		ksprintf(fna, "1:PRESETS/0%d_preset.pan", (uint32_t)presetNum);
	else
		ksprintf(fna, "1:PRESETS/%d_preset.pan", (uint32_t)presetNum);

	f_unlink(fna);
	f_mount(0, "1:", 0);
}
