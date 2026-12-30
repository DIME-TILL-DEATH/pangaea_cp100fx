#include <eeprom.h>
#include "ui_task.h"

#include "adc.h"
#include "lcd.h"
#include "pot.h"
#include "codec.h"

#include "footswitch.h"
#include "preset.h"
#include "system.h"
#include "dsp.h"

#include "display_task.h"
#include "io_task.h"
#include "filesystem_task.h"

#include "mainmenu.h"
#include "usbmenu.h"
#ifdef __DEV_BOARD__
#include "sharc_task.h"
#endif

TUITask *UITask = nullptr;

AbstractMenu *currentMenu = nullptr;
MainMenu *mainMenu = nullptr;
UsbMenu *usbMenu = nullptr;

TUITask::TUITask() :
		TTask()
{
	cmdQueue = new TQueue(32, sizeof(TUICmd));
}

TUITask::~TUITask()
{
	delete cmdQueue;
}

void TUITask::Code()
{
	mainMenu = new MainMenu();
	currentMenu = mainMenu;

	extern EventGroupHandle_t startEventGroup;
	xEventGroupSync(startEventGroup, EVENT_BIT_UITASK_STARTED, EVENT_ALL_TASK_STARTED, portMAX_DELAY);

#ifndef __MONO_MOD__
	Preset::Change(currentPresetNumber);
	CODEC_Send(0xa301);
#endif

#ifdef __DEV_BOARD__
    DisplayTask->Clear();
    DisplayTask->StringOut(0, 0, Font::fntSystem, Font::fnsNormal,
                           SharcTask->ldrError() ? "LDR: ERROR" : "LDR: OK");
    DisplayTask->StringOut(0, 1, Font::fntSystem, Font::fnsNormal, "DSP: STARTING");
    // A second wait on the existing group, not another all-task barrier.
    // The fallback also covers a stalled SHARC task (e.g. codec SPI wait).
    const auto bits = xEventGroupWaitBits(startEventGroup, EVENT_BIT_DSP_STARTUP_DONE,
                                        pdFALSE, pdTRUE, pdMS_TO_TICKS(2000));
    const bool finished = (bits & EVENT_BIT_DSP_STARTUP_DONE) != 0;
    const char* error = finished ? SharcTask->startupError() : "DSP start timeout";
    if (error) {
        DisplayTask->Clear();
        DisplayTask->StringOut(0, 0, Font::fntSystem, Font::fnsNormal, "DSP START ERROR");
        DisplayTask->StringOut(0, 1, Font::fntSystem, Font::fnsNormal, error);
        const char* detail = finished ? SharcTask->startupDetail() : nullptr;
        DisplayTask->StringOut(0, 2, Font::fntSystem, Font::fnsNormal,
                               detail ? detail : (SharcTask->ldrError() ? "LDR: ERROR" : "LDR: OK"));
        // Eight hex digits per count: LDR bytes queued / image size.
        char line[] = "00000000/00000000";
        const char hex[] = "0123456789ABCDEF";
        for (unsigned i = 0; i < 8; ++i) {
            line[7-i] = hex[(SharcTask->ldrQueued >> (4*i)) & 15u];
            line[16-i] = hex[(SharcTask->ldrSize >> (4*i)) & 15u];
        }
        DisplayTask->StringOut(0, 3, Font::fntSystem, Font::fnsNormal, line);
        // Keep the first error visible until MCU restart. Consume existing
        // UI commands without dispatching them; do not start UI timers.
        TUICmd ignored;
        for (;;) cmdQueue->Receive(&ignored, portMAX_DELAY);
    }
#endif
	mainMenu->show();

	// enable blink timer
	TIM_SetCounter(TIM4, 0);
	TIM_Cmd(TIM4, ENABLE);
	TIM_ITConfig(TIM4, TIM_IT_Update, ENABLE);

	//enable running string timer
	TIM_Cmd(TIM5, ENABLE);
	TIM_ITConfig(TIM5, TIM_IT_Update, ENABLE);

	TUICmd cmd;
	usbMenu = new UsbMenu(mainMenu);

	while(1)
	{
		cmdQueue->Receive(&cmd, portMAX_DELAY);

        // MSC exposes the internal preset volume exclusively. Keep the
        // existing USB screen and ignore preset/control commands meanwhile.
        if (UsbTask && UsbTask->storageActive() && cmd.type != UI_TASK &&
            cmd.type != UI_REFRESH_MENU) {
            if (cmd.type == UI_SHOW_MENU && cmd.showMenuParams.menu &&
                cmd.showMenuParams.menu != currentMenu)
                delete cmd.showMenuParams.menu;
            continue;
        }

		switch(cmd.type)
		{
			case UI_REFRESH_MENU:
			{
				currentMenu->refresh();
				break;
			}

			case UI_SHOW_MENU:
			{
				if(cmd.showMenuParams.menu)
				{
					currentMenu = cmd.showMenuParams.menu;
					cmd.showMenuParams.menu->show();
				}
				break;
			}

			case UI_RETURN_FROM_MENU:
			{
				currentMenu->returnToParent();
				break;
			}

			case UI_TASK:
			{
				if((GPIOA->IDR & GPIO_Pin_9)
#ifdef __MONO_MOD__
                    && !FileSystemTask->namBusy() && !FileSystemTask->irBusy()
#endif
                    && !usbMenu->isConnected() && currentMenu->menuType() != MENU_USB_SELECT)
				{
					// The USB selector is a shared menu, not an owned child.
					usbMenu->setTopLevelMenu(currentMenu);
					usbMenu->show();
				}
				currentMenu->task();
				break;
			}

			case UI_RUNNING_STRING:
			{
				StringOutParam *runningString = currentMenu->getRunningString();
				if(runningString) runningString->task();
				break;
			}

			case UI_KEYS_EVENTS:
			{
				currentMenu->keyEvent(cmd.keysEvents);
				break;
			}

			case UI_ENCODER_EVENTS:
			{
				currentMenu->encoderEvent(cmd.encoderEvents);
				break;
			}

			case UI_FSW_SINGLE_MODE_PRESS:
			{
				if(sys_para[System::FSW1_MODE + cmd.fswEvents.fsw] == Footswitch::FswMode::Single)
					Footswitch::press_execute(cmd.fswEvents.fsw);
				break;
			}

			case UI_FSW_DUAL_MODE_PRESS:
			{
				if(sys_para[System::FSW1_MODE + cmd.fswEvents.fsw] == Footswitch::FswMode::Double)
					Footswitch::press_execute(cmd.fswEvents.fsw);
				break;
			}

			case UI_FSW_DUAL_MODE_HOLD:
			{
				if(sys_para[System::FSW1_MODE + cmd.fswEvents.fsw] == Footswitch::FswMode::Double)
					Footswitch::hold_execute(cmd.fswEvents.fsw);
				break;
			}

			case UI_SET_PARAMETER:
			{
				cmd.setParamParams.funcHandler(cmd.setParamParams.value);
				currentMenu->refresh();
			}
		}
	}
}
