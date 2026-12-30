#include "cabbrowsermenu.h"

#include "system.h"
#include "preset.h"
#include "fs_browser.h"

#include "bitmaps.h"

#include "display_task.h"
#include "filesystem_task.h"
#include "sdtest_task.h"
#include "ui_task.h"
#include "sharc_task.h"

CabBrowserMenu::CabBrowserMenu(AbstractMenu *parent, uint8_t cabNumber)
{
	topLevelMenu = parent;
	m_menuType = MENU_CABBROWSER;

	m_cabNumber = cabNumber;
}

void CabBrowserMenu::show(TShowMode showMode)
{
	currentMenu = this;

	DisplayTask->SetIndicator(TIndicatorType::VOL_INDICATOR_OFF, DSP_INDICATOR_OUT);

	if(TSDTestTask::sdInitState == 1)
	{

		DisplayTask->Clear();

		if(TFsBrowser::impulseDirExist)
		{
#ifdef __MONO_MOD__
			if (showMode == FirstShow) request(TFsBrowser::bcLoadImp);
			else drawEntry();
#else
			FileSystemTask->SendCommand(TFsBrowser::bcCurrent);
			FileSystemTask->SendCommand(TFsBrowser::bcLoadImp);
			processBrowserResponse();
#endif
			refresh();
		}
		else
		{
			DisplayTask->StringOut(0, 1, Font::fntSystem, Font::fnsNormal, (uint8_t*)"There is no directory"); //imp_dir_n
			DisplayTask->StringOut(42, 3, Font::fntSystem, Font::fnsNormal, (uint8_t*)"IMPULSE");	//imp_dir_no
			UITask->Delay(1000);
			DisplayTask->Clear();

			topLevelMenu->returnFromChildMenu();
		}
	}
	else
	{
		DisplayTask->Clear();

		if(!TSDTestTask::sdInitState)
			DisplayTask->StringOut(6, 1, Font::fntSystem, Font::fnsNormal, (uint8_t*)"MicroSD is not ready"); //sd_nr
		else
			DisplayTask->StringOut(0, 1, Font::fntSystem, Font::fnsNormal, (uint8_t*)"MicroSD is loading..");  //sd_lo

		UITask->Delay(1000);
		DisplayTask->Clear();

		topLevelMenu->returnFromChildMenu();
	}
}

void CabBrowserMenu::keyUp()
{
#ifdef __MONO_MOD__
	if (m_waiting) return;
	// Merely visiting an invalid file cannot have changed the active IR.
	if (m_previewChanged)
	{
		request(TFsBrowser::bcRestoreImp);
		return;
	}
#else
	ir_cab_restore(m_cabNumber);
#endif
	topLevelMenu->returnFromChildMenu();
}

void CabBrowserMenu::encoderPressed()
{
#ifdef __MONO_MOD__
	if (m_waiting || !m_canSelect) return;
	request(TFsBrowser::bcAction);
#else
	FileSystemTask->SendCommand(TFsBrowser::bcAction);

	const auto response = FileSystemTask->GetResponseBlocking();
	if (response.responseType == TFileSystemTask::rpFileSelected)
	{
		ir_cab_setter(m_cabNumber);
		topLevelMenu->returnFromChildMenu();
	}
	else refresh();
#endif
}

void CabBrowserMenu::encoderCounterClockwise()
{
#ifdef __MONO_MOD__
	if (m_waiting) return;
	request(TFsBrowser::bcPrev);
#else
	FileSystemTask->SendCommand(TFsBrowser::bcPrev);
	processBrowserResponse();
	refresh();
#endif
}

void CabBrowserMenu::encoderClockwise()
{
#ifdef __MONO_MOD__
	if (m_waiting) return;
	request(TFsBrowser::bcNext);
#else
	FileSystemTask->SendCommand(TFsBrowser::bcNext);
	processBrowserResponse();
	refresh();
#endif
}

#ifdef __MONO_MOD__
CabBrowserMenu::~CabBrowserMenu()
{
	if (m_waiting) FileSystemTask->abandonIrResponse();
}

void CabBrowserMenu::request(TFsBrowser::browse_command_t action)
{
	if (m_waiting) return;
	if (!FileSystemTask->requestIr(action)) return;

	m_canSelect = false;
	m_request = action;
	m_waiting = true;
}

void CabBrowserMenu::task()
{
	if (m_waiting && FileSystemTask->irResponseReady()) { refresh(); return; }
	if (footer.advance(blinkFlag)) drawFooter();
}

void CabBrowserMenu::pollIr()
{
	TFileSystemTask::IrView view;
	if (!m_waiting || !FileSystemTask->takeIrResponse(view)) return;

	m_waiting = false;
	const bool changed = !m_drawn ||
		kgp_sdk_libc::strcmp(m_directory, view.directory) ||
		kgp_sdk_libc::strcmp(m_name, view.name);
	kgp_sdk_libc::memcpy(m_directory, view.directory, sizeof m_directory);
	kgp_sdk_libc::memcpy(m_name, view.name, sizeof m_name);
	fileIndex = view.fileIndex;
	fileCount = view.fileCount;

	char format[16] = {};
	if (view.format.unsupported && view.format.sampleRate > 0 &&
		view.format.sampleRate < 1000000u && view.format.bits <= 64u) {
		using namespace BrowserPresentation;
		char* end = number(format, view.format.sampleRate / 1000u);
		if (view.format.sampleRate % 1000u)
		{
			*end++ = ',';
			end = number(end, (view.format.sampleRate % 1000u) / 100u);
		}
		end = number(append(end, "/"), view.format.bits);
		if (view.format.channels != 1) append(end, view.format.channels == 2 ? "S" : "M");
		if (view.format.encoding != 1) append(end, "F");
	}
	else if (view.format.unsupported) BrowserPresentation::append(format, "WAV");
	footer.notify(format, blinkFlag);

	if (m_request == TFsBrowser::bcRestoreImp)
	{
		const bool restored = view.response == TFileSystemTask::rpFileLoaded;
		ir_cab_restore_finish(m_cabNumber, restored);
		if (restored)
		{
			topLevelMenu->returnFromChildMenu();
			return;
		}

		// Failed restore disables IR via the existing setter. Do not trap
		// the user in the browser or block UI with an error delay.
		m_previewChanged = false;
		updateEntry(changed, view.response == TFileSystemTask::rpIrDspError, view.dspError);
		return;
	}

	if (view.response == TFileSystemTask::rpFileSelected)
	{
		ir_cab_setter(m_cabNumber);
		ir_volume1_setter(currentPreset.paramData.cab1.volume);
		ir_pan1_setter(currentPreset.paramData.cab1.pan);
		topLevelMenu->returnFromChildMenu();
		return;
	}

	if (view.response == TFileSystemTask::rpFileLoaded)
	{
		m_previewChanged = true;
		m_canSelect = true;
		// Audition also enables a reused, previously bypassed image.
		// Keep the confirmed preset's enable byte unchanged until confirm.
		SharcTask->setParameter(DSP_ADDRESS_CAB, IR_VOLUME1_POS, currentPreset.paramData.cab1.volume);
		SharcTask->setParameter(DSP_ADDRESS_CAB, IR_PAN1_POS, currentPreset.paramData.cab1.pan);
		SharcTask->setParameter(DSP_ADDRESS_MODULES_ENABLE, ENABLE_CAB, 1);
	}
	else if (view.response == TFileSystemTask::rpDirSelected)
	{
		m_canSelect = view.type == fotDir;
		// The new directory's initial file, if any, must be auditioned
		// before it can be confirmed.
		if (view.type == fotFile) request(TFsBrowser::bcLoadImp);
	}
	else if (view.response != TFileSystemTask::rpFileInvalid)
	{
		// An interrupted activation may have changed the audible state.
		m_previewChanged = true;
	}
	updateEntry(changed, view.response == TFileSystemTask::rpIrDspError, view.dspError);
}

void CabBrowserMenu::updateEntry(bool changed, bool failed, int error)
{
	m_dspFailed = failed;
	m_dspError = error;

	if (changed) drawEntry();
	else drawFooter();
}

void CabBrowserMenu::drawFooter()
{
	char message[] = "DSP error: 0x00";
	char compact[] = "DSP 0x00";
	const char* status = "";
	if (m_dspFailed)
	{
		status = "DSP error";
		if (m_dspError >= 0 && m_dspError <= 255)
		{
			static const char hex[] = "0123456789ABCDEF";
			message[13] = hex[(m_dspError >> 4) & 15];
			message[14] = hex[m_dspError & 15];
			if (fileIndex)
			{
				compact[6] = message[13]; compact[7] = message[14];
			}
			status = fileIndex ? compact : message;
		}
	}
	footer.draw(status, fileIndex, fileCount);
}

void CabBrowserMenu::drawEntry()
{
	DisplayTask->Clear();
	char dirNameBuf[22] = {};
	const unsigned limit = Font::symbolsOnLine(Font::fntSystem);
	BrowserPresentation::directoryLabel(m_directory, dirNameBuf, limit);
	DisplayTask->StringOut(4, 0, Font::fntSystem, Font::fnsNormal, dirNameBuf);

	// Reuse the normal TIM5 running-string API for long file names.
	// Short names and the original row/position remain unchanged.
	const bool running = kgp_sdk_libc::strlen(m_name) > limit - 1;
	m_runningName.setDisplayPosition(4);
	m_runningName.setRunning(running, this);
	m_runningName.printParam(1);
	if (running) m_runningName.resetRunning();

	drawFooter();
	m_drawn = true;
}
#else
void CabBrowserMenu::processBrowserResponse()
{

	TFileSystemTask::TResponse browserResponse;
	browserResponse = FileSystemTask->GetResponseBlocking();

	switch(browserResponse.responseType)
	{
		case TFileSystemTask::rpFileLoaded:
		{
			if(m_cabNumber == 0)
				SharcTask->sendCab1Data(&browserResponse.file.buffer[0], &browserResponse.file.buffer[CAB_DATA_SIZE]); //gui_send(16, 1);
			else
				SharcTask->sendCab2Data(browserResponse.file.buffer);

			if(m_cabNumber == 0) SharcTask->setParameter(DSP_ADDRESS_CAB, IR_VOLUME1_POS, currentPreset.modulesBuf[IR_VOLUME1]);
			else SharcTask->setParameter(DSP_ADDRESS_CAB, IR_VOLUME2_POS, currentPreset.modulesBuf[IR_VOLUME2]);

			switch(m_cabNumber)
			{
				case 0:
				{
					SharcTask->sendCab1Data(&browserResponse.file.buffer[0], &browserResponse.file.buffer[CAB_DATA_SIZE]);
					SharcTask->setParameter(DSP_ADDRESS_CAB, IR_VOLUME1_POS, currentPreset.modulesBuf[IR_VOLUME1]);
					break;
				}
				case 1:
				{
					SharcTask->sendCab2Data(browserResponse.file.buffer);
					SharcTask->setParameter(DSP_ADDRESS_CAB, IR_VOLUME2_POS, currentPreset.modulesBuf[IR_VOLUME2]);
					break;
				}
				case 2:
				{
					SharcTask->sendCab1Data(&browserResponse.file.buffer[0], &browserResponse.file.buffer[CAB_DATA_SIZE]);
					SharcTask->setParameter(DSP_ADDRESS_CAB, IR_VOLUME1_POS, currentPreset.modulesBuf[IR_VOLUME1]);
					SharcTask->sendCab2Data(browserResponse.file.buffer);
					SharcTask->setParameter(DSP_ADDRESS_CAB, IR_VOLUME2_POS, currentPreset.modulesBuf[IR_VOLUME2]);
					break;
				}
				default: break;
			}

			ir_on_setter(1);

			break;
		}

		case TFileSystemTask::rpFileInvalid:
		{
			if(m_cabNumber == 0) SharcTask->setParameter(DSP_ADDRESS_CAB, IR_VOLUME1_POS, currentPreset.modulesBuf[IR_VOLUME1]/2);
			else SharcTask->setParameter(DSP_ADDRESS_CAB, IR_VOLUME2_POS, currentPreset.modulesBuf[IR_VOLUME2]/2);

			break;
		}

		default: break;
	}
}
#endif

void CabBrowserMenu::refresh()
{
#ifdef __MONO_MOD__
	pollIr();
#else
	DisplayTask->Clear();
	char dirNameBuf[32];
	kgp_sdk_libc::memset(dirNameBuf, 0, 32);
	const auto& directory = FileSystemTask->Object().dir;
	const unsigned limit = Font::symbolsOnLine(Font::fntSystem);
	const unsigned count = directory.length() < limit ? directory.length() : limit;
	kgp_sdk_libc::memcpy(dirNameBuf, directory.c_str(), count);

	if(FileSystemTask->Object().dir.length() > Font::symbolsOnLine(Font::fntSystem))
	{
		dirNameBuf[Font::symbolsOnLine(Font::fntSystem) - 2] = '.';
		dirNameBuf[Font::symbolsOnLine(Font::fntSystem) - 3] = '.';
		dirNameBuf[Font::symbolsOnLine(Font::fntSystem) - 4] = '.';
	}

	DisplayTask->StringOut(4, 0, Font::fntSystem, Font::fnsNormal, dirNameBuf);
	DisplayTask->StringOut(4, 1, Font::fntSystem, Font::fnsNormal, (uint8_t*)FileSystemTask->Object().name.c_str());

#endif
}
