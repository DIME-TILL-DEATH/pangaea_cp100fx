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
    switch (state) {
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
}

void NamBrowserMenu::refresh()
{
    const Nam::View view = FileSystemTask->namView();
    lastState = view.state;
    lastPercent = view.percent;
    lastRevision = view.revision;
    wasBusy = FileSystemTask->namBusy();
    hadCard = TSDTestTask::sdInitState == 1;

    DisplayTask->Clear();
    DisplayTask->StringOut(0, 0, Font::fntSystem, Font::fnsNormal,
                           hadCard && view.directory[0] ? view.directory : "/NAM");
    if (!hadCard) {
        DisplayTask->StringOut(0, 1, Font::fntSystem, Font::fnsNormal, message(Nam::Result::NoCard));
        return;
    }

    char first[21] = {};
    for (unsigned i = 0; i < 20; ++i) first[i] = view.name[i];
    DisplayTask->StringOut(0, 1, Font::fntSystem, Font::fnsNormal, first);
    DisplayTask->StringOut(0, 2, Font::fntSystem, Font::fnsNormal, view.name + 20);

    const char* status = message(view.state);
    if (view.state == Nam::Result::Selected && view.folder)
        status = "Press to open";
    else if (view.json && view.state == Nam::Result::Reading)
        status = "Preparing A2-Full";
    DisplayTask->StringOut(0, 3, Font::fntSystem, Font::fnsNormal, status);

    if (view.state == Nam::Result::Sending) {
        char progress[] = "   %";
        if (lastPercent == 100) progress[0] = '1';
        if (lastPercent >= 10) progress[1] = '0' + (lastPercent / 10) % 10;
        progress[2] = '0' + lastPercent % 10;
        DisplayTask->StringOut(60, 3, Font::fntSystem, Font::fnsNormal, progress);
    }
}
#endif
