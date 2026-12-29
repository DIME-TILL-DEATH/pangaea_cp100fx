#include "usbmenu.h"

#include "ui_task.h"
#include "display_task.h"
#include "usb_task.h"
#include "../../usb/device.h"

const uint8_t UsbMenu::strUsbMenu[][19];
const uint8_t UsbMenu::strPositions[4];

UsbMenu::UsbMenu(AbstractMenu* parent)
{
	topLevelMenu = parent;
	m_menuType = MENU_USB_SELECT;
}

void UsbMenu::show(TShowMode showMode)
{
	currentMenu = this;

	connectionStarted = false;
	m_countOff = 20;
	autoconnectOn = true;

	DisplayTask->Clear();
	for(uint8_t i = 0; i < 3; ++i)
		DisplayTask->StringOut(strPositions[i], i, Font::fntSystem, Font::fnsNormal, &strUsbMenu[i][0]);

	DisplayTask->StringOut(strPositions[3], 3, Font::fntSystem, Font::fnsNormal, &strUsbMenu[3][0]);
	DisplayTask->ParamIndNum(strPositions[3] + 18*6, 3, m_countOff/2);
}

void UsbMenu::task()
{
	if(isConnected()) return;

	if(!Usb::cablePresent()) {
		topLevelMenu->returnFromChildMenu(TReturnMode::KeepChild);
		return;
	}

	if(connectionStarted) {
		// Backend could not acquire storage or allocate its RTOS objects.
		show(ReturnShow);
		autoconnectOn = false;
	}

	DisplayTask->StringOut(strPositions[m_parNum], m_parNum, Font::fntSystem, FONT_BLINKING, &strUsbMenu[m_parNum][0]);

	if(autoconnectOn)
	{
		if(blinkFlag)
		{
			if(m_countOff > 0)
			{
				m_countOff--;
				DisplayTask->ParamIndNum(strPositions[3] + 18*6, 3, m_countOff/2);
			}
			else
			{
				encoderPressed();
			}
		}
	}
	else
	{
		DisplayTask->ClearString(0, 3, Font::fntSystem, 21*6);
	}
}

void UsbMenu::encoderPressed()
{
	if(isConnected() || !Usb::cablePresent()) return;

	usb_connect_type = static_cast<TUsbTask::TMode>(m_parNum);
	if(!startUsb()) return;
	connectionStarted = true;

	switch(usb_connect_type)
	{
		case TUsbTask::mMSC:
		{
			DisplayTask->Clear();
			DisplayTask->StringOut(6, 1, Font::fntSystem, Font::fnsNormal, (uint8_t*)"CP100FX connected as");
			DisplayTask->StringOut(30, 2, Font::fntSystem, Font::fnsNormal, (uint8_t*)"Mass storage");
			break;
		}

		case TUsbTask::mCDC:
		case TUsbTask::mAudio:
		{
			// Serial and audio leave the normal processor UI available.
			currentMenu = topLevelMenu;
			topLevelMenu->returnFromChildMenu(AbstractMenu::TReturnMode::KeepChild);

			break;
		}
	}

}

void UsbMenu::encoderClockwise()
{
	if(isConnected()) return;

	if(m_parNum < 2)
	{
		DisplayTask->StringOut(strPositions[m_parNum], m_parNum, Font::fntSystem, Font::fnsNormal, &strUsbMenu[m_parNum][0]);
		++m_parNum;
	}
	restartBlinking(0);

	autoconnectOn = false;
}

void UsbMenu::encoderCounterClockwise()
{
	if(isConnected()) return;

	if(m_parNum > 0)
	{
		DisplayTask->StringOut(strPositions[m_parNum], m_parNum, Font::fntSystem, Font::fnsNormal, &strUsbMenu[m_parNum][0]);
		--m_parNum;
	}
	restartBlinking(0);

	autoconnectOn = false;
}

bool UsbMenu::startUsb()
{
	return UsbTask && UsbTask->start(usb_connect_type);
}

void UsbMenu::stopUsb()
{
	if(UsbTask) UsbTask->requestStop();
}
