#include "nambrowsermenu.h"
#include <cstdio>
#include <cstring>

AbstractMenu* currentMenu;
bool AbstractMenu::blinkFlag = false;
Screen screen;
Screen* DisplayTask = &screen;
FileWorker worker;
FileWorker* FileSystemTask = &worker;
int TSDTestTask::sdInitState;

int main()
{
    AbstractMenu parent;
    NamBrowserMenu menu(&parent);
    menu.show();
    assert(currentMenu == &menu && screen.rows[1] == "MicroSD not ready");
    TSDTestTask::sdInitState = 1;
    worker.view.state = Nam::Result::Selected;
    std::strcpy(worker.view.name, "01234567890123456789Full.N2P1");
    menu.task();
    assert(worker.last == Nam::Action::Open && screen.rows[2] == "Full.N2P1");
    menu.encoderClockwise();
    assert(worker.last == Nam::Action::Next);
    menu.encoderCounterClockwise();
    assert(worker.last == Nam::Action::Previous);
    menu.encoderPressed();
    assert(worker.last == Nam::Action::Load);
    worker.busy = true;
    worker.view.state = Nam::Result::Sending;
    worker.view.percent = 50;
    menu.task();
    assert(screen.rows[3].find("50%") != std::string::npos);
    worker.view.percent = 100;
    worker.view.state = Nam::Result::Checking;
    menu.task();
    assert(screen.rows[3] == "Checking on DSP");
    worker.view.state = Nam::Result::Switching;
    menu.task();
    assert(screen.rows[3] == "Switching profile");
    menu.key2();
    assert(parent.master);
    worker.view.json = true;
    worker.view.state = Nam::Result::Playing;
    worker.busy = false;
    menu.task();
    assert(screen.rows[0] == "/NAM" && screen.rows[2] == "Full.N2P1");
    assert(screen.rows[3] == "Profile loaded");

    worker.view.state = Nam::Result::Selected;
    worker.view.folder = true;
    std::strcpy(worker.view.directory, "0:/NAM/Clean");
    std::memset(worker.view.name, 0, sizeof worker.view.name);
    std::strcpy(worker.view.name, "..");
    menu.task();
    assert(screen.rows[0] == "//Clean" && screen.rows[1] == "..");
    assert(screen.rows[3] == "Press to open");

    std::strcpy(worker.view.name, "Lead");
    ++worker.view.revision;
    menu.task();
    assert(screen.rows[1] == "Lead");
    menu.encoderPressed();
    assert(worker.last == Nam::Action::Load);
    worker.view.folder = false;
    worker.view.fileIndex = 1;
    worker.view.fileCount = 7;
    worker.view.profile = Nam::ProfileKind::Light;
    worker.view.unsupported = true;
    ++worker.view.revision;
    menu.task();
    assert(screen.rows[3] == "A2Light-UNSUPPORTED");
    for (unsigned i=0;i<7;++i) {
        AbstractMenu::blinkRoutine(); menu.task();
        assert(screen.rows[3] == "A2Light-UNSUPPORTED");
    }
    AbstractMenu::blinkRoutine(); menu.task();
    assert(screen.rows[3].size() == 21 && screen.rows[3].substr(15) == "1 of 7");
    puts("NAM menu, count, unsupported format, card detection, browsing, confirmation, progress and Master shortcut PASS");
}
