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
    case Result::NoDirectory: return "No /NAM directory";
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
    if (present && !hadCard) FileSystemTask->requestNam(Nam::Action::Open);
    const Nam::View view = FileSystemTask->namView();
    if (present != hadCard || wasBusy != FileSystemTask->namBusy() ||
        lastState != view.state || lastPercent != view.percent) refresh();
}

// Two 10-character columns on the 128-pixel display.
static void timesRow(unsigned row, const char* left, uint32_t first, const char* right, uint32_t second)
{
    char line[21] = {};
    for (unsigned column = 0; column < 2; ++column) {
        char* field = line + 10 * column;
        const char* label = column ? right : left;
        uint32_t ms = column ? second : first;
        for (unsigned i = 0; i < 10; ++i) field[i] = ' ';
        for (unsigned i = 0; i < 4 && label[i]; ++i) field[i] = label[i];
        if (ms > 99999) {
            for (unsigned i = 4; i < 9; ++i) field[i] = '+';
            continue;
        }
        unsigned end = 9;
        do {
            field[--end] = char('0' + ms % 10);
            ms /= 10;
        } while (ms);
    }
    DisplayTask->StringOut(0, row, Font::fntSystem, Font::fnsNormal, line);
}

void NamBrowserMenu::refresh()
{
    const Nam::View view = FileSystemTask->namView();
    lastState = view.state;
    lastPercent = view.percent;
    wasBusy = FileSystemTask->namBusy();
    hadCard = TSDTestTask::sdInitState == 1;
    DisplayTask->Clear();
    const bool loaded = hadCard && view.state == Nam::Result::Playing;
    const char* title = view.json ? "/NAM  JSON    Up:Back" : "/NAM  BIN     Up:Back";
    if (!view.name[0] || !hadCard) title = "/NAM          Up:Back";
    if (loaded) title = view.json ? "NAM loaded       [ms]" : "BIN loaded       [ms]";
    DisplayTask->StringOut(0, 0, Font::fntSystem, Font::fnsNormal, title);
    if (!hadCard) {
        DisplayTask->StringOut(0, 1, Font::fntSystem, Font::fnsNormal, message(Nam::Result::NoCard));
        return;
    }
    char first[21] = {};
    for (unsigned i = 0; i < 20; ++i) first[i] = view.name[i];
    DisplayTask->StringOut(0, 1, Font::fntSystem, Font::fnsNormal, first);
    if (loaded) {
        const auto& t = view.timing;
        timesRow(2, "Prep", t.prepareMs, "Send", t.sendMs);
        timesRow(3, "DSP", t.dspMs, "All", t.totalMs());
        return;
    }
    DisplayTask->StringOut(0, 2, Font::fntSystem, Font::fnsNormal, view.name + 20);
    const char* status = view.json && view.state == Nam::Result::Reading
                       ? "Preparing A2-Full" : message(view.state);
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
