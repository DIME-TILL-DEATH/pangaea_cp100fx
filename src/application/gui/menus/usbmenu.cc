#include "usbmenu.h"

#include "ui_task.h"
#include "display_task.h"
#include "usb_task.h"
#include "../../usb/device.h"

const uint8_t UsbMenu::strUsbMenu[][19];
const uint8_t UsbMenu::strPositions[3];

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
	DisplayTask->StringOut(strPositions[0], 0, Font::fntSystem, Font::fnsNormal, &strUsbMenu[0][0]);
	DisplayTask->StringOut(strPositions[1], 1, Font::fntSystem, Font::fnsNormal, &strUsbMenu[1][0]);
	DisplayTask->StringOut(strPositions[2], 3, Font::fntSystem, Font::fnsNormal, &strUsbMenu[2][0]);
	DisplayTask->ParamIndNum(strPositions[2] + 18*6, 3, m_countOff);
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
				DisplayTask->ParamIndNum(strPositions[2] + 18*6, 3, m_countOff/2);
			}
			else
			{
				encoderPressed();
			}
		}
	}
	else
	{
		DisplayTask->ClearString(0, 3, Font::fntSystem, 22*6);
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
			DisplayTask->StringOut(6, 1, Font::fntSystem, Font::fnsNormal, (uint8_t*)"cp100fx connected as");
			DisplayTask->StringOut(30, 2, Font::fntSystem, Font::fnsNormal, (uint8_t*)"mass storage");
			break;
		}

		case TUsbTask::mCDC:
		{
			DisplayTask->Clear();
			DisplayTask->StringOut(6, 1, Font::fntSystem, Font::fnsNormal, (uint8_t*)"cp100fx connected as");
			DisplayTask->StringOut(22, 2, Font::fntSystem, Font::fnsNormal, (uint8_t*)"audio + serial");

			currentMenu = topLevelMenu;
			topLevelMenu->returnFromChildMenu(AbstractMenu::TReturnMode::KeepChild);

			break;
		}
	}

}

void UsbMenu::encoderClockwise()
{
	if(isConnected()) return;

	if(m_parNum < 1) m_parNum++;

	DisplayTask->StringOut(strPositions[0], 0, Font::fntSystem, Font::fnsNormal, &strUsbMenu[0][0]);
	restartBlinking(0);

	autoconnectOn = false;
}

void UsbMenu::encoderCounterClockwise()
{
	if(isConnected()) return;

	if(m_parNum > 0) m_parNum--;

	DisplayTask->StringOut(strPositions[1], 1, Font::fntSystem, Font::fnsNormal, &strUsbMenu[1][0]);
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
