#ifdef __MONO_MOD__
#include "nambrowsermenu.h"
#include "display_task.h"
#include "filesystem_task.h"
#include "sdtest_task.h"

NamBrowserMenu::NamBrowserMenu(AbstractMenu* parent)
{
	topLevelMenu = parent;
	m_menuType = MENU_NAM_BROWSER;
}

void NamBrowserMenu::show(TShowMode mode)
{
	currentMenu = this;
	DisplayTask->SetIndicator(TIndicatorType::VOL_INDICATOR_OFF, DSP_INDICATOR_OUT);
	if (mode == FirstShow) FileSystemTask->requestNam(Nam::Action::Open);

	refresh();
}

void NamBrowserMenu::encoderClockwise() { FileSystemTask->requestNam(Nam::Action::Next); }
void NamBrowserMenu::encoderCounterClockwise() { FileSystemTask->requestNam(Nam::Action::Previous); }
void NamBrowserMenu::encoderPressed() { FileSystemTask->requestNam(Nam::Action::Load); }
void NamBrowserMenu::key2() { topLevelMenu->key2(); }

static const char* message(Nam::Result state)
{
	using Nam::Result;
	switch (state)
	{
	case Result::NoCard: return "MicroSD not ready";
	case Result::NoDirectory: return "Directory not found";
	case Result::Empty: return "No NAM or N2P1 files";
	case Result::Selected: return "Press to load";
	case Result::Reading: return "Checking SD file";
	case Result::Sending: return "Sending";
	case Result::Checking: return "Checking on DSP";
	case Result::Switching: return "Switching profile";
	case Result::Playing: return "Profile loaded";
	case Result::FileError: return "SD read error";
	case Result::Invalid: return "Invalid N2P1";
	case Result::InvalidJson: return "Invalid NAM";
	case Result::NoFull: return "No A2-Full 48k";
	case Result::AmbiguousFull: return "Multiple A2-Full";
	case Result::NoMemory: return "Not enough RAM";
	case Result::LinkError: return "DSP link error";
	case Result::DspError: return "DSP load error";
	case Result::Timeout: return "DSP timeout";
	}
	return "Error";
}

void NamBrowserMenu::task()
{
	const bool present = TSDTestTask::sdInitState == 1;
	if (present && !hadCard)
		FileSystemTask->requestNam(Nam::Action::Open);

	const Nam::View view = FileSystemTask->namView();

	if (present != hadCard || wasBusy != FileSystemTask->namBusy() ||
		lastState != view.state || lastPercent != view.percent ||
		lastRevision != view.revision) refresh();
	else if (hadCard && footer.advance(blinkFlag)) drawFooter(view);
}

void NamBrowserMenu::refresh()
{
	const Nam::View view = FileSystemTask->namView();

	if (lastRevision != view.revision || lastState != view.state)
	{
		const char* format = !view.unsupported ? nullptr :
			view.profile == Nam::ProfileKind::Light ? "A2Light" : "NAM";
		footer.notify(format, blinkFlag);
	}

	lastState = view.state;
	lastPercent = view.percent;
	lastRevision = view.revision;
	wasBusy = FileSystemTask->namBusy();
	hadCard = TSDTestTask::sdInitState == 1;

	DisplayTask->Clear();

	char directory[22] = {};
	BrowserPresentation::directoryLabel(view.directory, directory, sizeof directory);
	DisplayTask->StringOut(0, 0, Font::fntSystem, Font::fnsNormal,
						   hadCard && directory[0] ? directory : "/NAM");
	if (!hadCard)
	{
		footer.notify("", blinkFlag);
		DisplayTask->StringOut(0, 1, Font::fntSystem, Font::fnsNormal, message(Nam::Result::NoCard));
		return;
	}

	char first[21] = {}, second[21] = {};
	for (unsigned i = 0; i < 20 && view.name[i]; ++i) first[i] = view.name[i];
	for (unsigned i = 0; i < 20 && view.name[20 + i]; ++i) second[i] = view.name[20 + i];

	DisplayTask->StringOut(0, 1, Font::fntSystem, Font::fnsNormal, first);
	DisplayTask->StringOut(0, 2, Font::fntSystem, Font::fnsNormal, second);
	drawFooter(view);
}

void NamBrowserMenu::drawFooter(const Nam::View& view)
{
	const char* status = message(view.state);
	if (view.unsupported) status = "";
	else if (view.state == Nam::Result::Selected && view.folder)
		status = "Press to open";
	else if (view.json && view.state == Nam::Result::Reading)
		status = "Preparing A2-Full";

	char progress[16] = {};
	if (view.state == Nam::Result::Sending)
	{
		BrowserPresentation::append(BrowserPresentation::number(
			BrowserPresentation::append(progress, "Sending "), view.percent), "%");
		status = progress;
	}

	footer.draw(status, view.fileIndex, view.fileCount);
}
#endif
