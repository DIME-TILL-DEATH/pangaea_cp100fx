 
#define __KLIBC_WRAPS_IMPL__

#include "appdefs.h"
#include "sdk_port.h"

#include "eeprom.h"
#include "system.h"
#include "periphery.h"
#include "AT45DB321.h"
#include "lcd.h"
#include "serial.h"
#include "gpio.h"
#include "pot.h"
#include "hw_timers.h"
#include "sharc.h"
#include "codec.h"

#include "bitmaps.h"
#include "param_bitmap.h"

#include "filesystem_task.h"
#include "display_task.h"
#include "io_task.h"
#include "ui_task.h"
#include "tuner_task.h"
#include "controllers_task.h"
#include "sdtest_task.h"
#include "midi_task.h"
#include "usb_task.h"
#include "console_task.h"
#include "sharc_task.h"
#ifdef __MONO_MOD__
#include "master_setters.h"
#endif


EventGroupHandle_t startEventGroup;

int main(void)
{
	sysclock = GetCpuClock();
#ifdef __MONO_MOD__
    SHARC_HoldReset();
    CODEC_Init(); // Assert PDN before storage, display and shared SPI setup.
#endif

	LCD_Init();
	display_start(0);

	AT45DB321_Init();
	HW_Delay(0xfffff);

	EEPROM_Start();
#ifdef __MONO_MOD__
    master_volume_init();
    // Initialize CCM before any menu or task reads it. No preset file I/O.
    kgp_sdk_libc::memset(&currentPreset, 0, sizeof currentPreset);
    Preset::SetDefaultValues(&currentPreset);
    currentPreset.paramData.cab1.volume = IR_MAX;
    currentPreset.paramData.cab1.pan = IR_CENTER;
    currentPreset.paramData.switches.cab = 0;
    currentPreset.paramData.switches.gate = 0;
    currentPreset.paramData.gate.threshold = GATE_DEFAULT_THRESHOLD;
    currentPreset.paramData.gate.attack = GATE_DEFAULT_ATTACK;
    currentPreset.paramData.gate.decay = GATE_DEFAULT_DECAY;
#endif

	HW_GpioInit();
	HW_ExtiInit();
	HW_PotInit();

	HW_I2sInit();
	HW_UartInit();

	HW_TimersInit();

	SHARC_SpiInit(TSharcSpiMode::SPI_SLAVE);
#ifdef __DEV_BOARD__
    unsigned ldrQueued, ldrSize;
    const char* ldrError = SHARC_StartupLoad(&ldrQueued, &ldrSize);
#else
	SHARC_StartupLoad();
#endif
	SHARC_SpiInit(TSharcSpiMode::SPI_MASTER);
#ifndef __MONO_MOD__
	CODEC_Init();
#endif

	display_start(1);
#ifndef __MONO_MOD__
	SHARC_LoadAllData();
#endif

	HW_PinUsbInit();

	startEventGroup = xEventGroupCreate();

	FileSystemTask = new TFileSystemTask();
	FileSystemTask->Create("FileSystem", 30*configMINIMAL_STACK_SIZE, 0);

	DisplayTask = new TDisplayTask();
	DisplayTask->Create("Display", 40*configMINIMAL_STACK_SIZE, 0);

	IOTask = new TIOTask();
	IOTask->Create("InOut", 20*configMINIMAL_STACK_SIZE, 0);

	UITask = new TUITask();
	UITask->Create("UserInterface", 40*configMINIMAL_STACK_SIZE, 0);

	TunerTask = new TTunerTask();
	TunerTask->Create("Tuner", 20*configMINIMAL_STACK_SIZE, 0);

	ControllersTask = new TControllersTask();
	ControllersTask->Create("Controllers", 10*configMINIMAL_STACK_SIZE, 0);

	SDTestTask = new TSDTestTask();
	SDTestTask->Create("SD_TEST", configMINIMAL_STACK_SIZE, 0);

	MidiTask = new TMidiTask();
	MidiTask->Create("MidiSend", 10*configMINIMAL_STACK_SIZE, 1);

	SharcTask = new TSharcTask();
#ifdef __DEV_BOARD__
    SharcTask->setBootResult(ldrError);
    SharcTask->ldrQueued = ldrQueued;
    SharcTask->ldrSize = ldrSize;
#endif
#ifdef __MONO_MOD__
    SharcTask->Create("SharcSendData", 7*configMINIMAL_STACK_SIZE, 0);
#else
    SharcTask->Create("SharcSendData", 5*configMINIMAL_STACK_SIZE, 0);
#endif

	ConsoleTask = new TConsoleTask(256);
	ConsoleTask->Create("CONS", 20*configMINIMAL_STACK_SIZE, 0);

	UsbTask = new TUsbTask();
	UsbTask->Create("USB", 10*configMINIMAL_STACK_SIZE, 1);

	TScheduler::StartScheduler();
}
//---------------------------------------------------------------------------
