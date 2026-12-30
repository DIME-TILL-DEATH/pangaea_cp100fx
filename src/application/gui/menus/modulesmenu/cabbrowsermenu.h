#ifndef _CABBROWSERMENU_H_
#define _CABBROWSERMENU_H_

#include "abstractmenu.h"
#ifdef __MONO_MOD__
#include "fs_browser.h"
#include "browserfooter.h"
#endif

class CabBrowserMenu: public AbstractMenu
{
public:
	CabBrowserMenu(AbstractMenu *parent, uint8_t cabNumber);

	void show(TShowMode showMode = FirstShow) override;

	void encoderPressed() override;
	void encoderCounterClockwise() override;
	void encoderClockwise() override;

	void keyUp() override;

	void refresh() override;
#ifdef __MONO_MOD__
	~CabBrowserMenu() override;
	void task() override;
#endif

private:
	uint8_t m_cabNumber{0};
#ifdef __MONO_MOD__
	TFsBrowser::browse_command_t m_request = TFsBrowser::bcLoadImp;
	bool m_waiting = false;
	bool m_canSelect = false;
	bool m_previewChanged = false;

	char m_directory[_MAX_LFN + 1] = {};
	char m_name[_MAX_LFN + 1] = {};
	StringOutParam m_runningName{m_name};
	bool m_drawn = false;

	void request(TFsBrowser::browse_command_t action);

	bool m_dspFailed = false;
	int m_dspError = -1;

	void pollIr();
	void drawEntry();

	BrowserPresentation::Footer footer;
	unsigned fileIndex = 0, fileCount = 0;

	void drawFooter();
	void updateEntry(bool changed, bool failed, int error);
#else
	void processBrowserResponse();
#endif
};

#endif /* SRC_APPLICATION_GUI_MENUS_CABBROWSERMENU_H_ */
