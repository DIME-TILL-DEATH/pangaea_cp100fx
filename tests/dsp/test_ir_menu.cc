#include "cabbrowsermenu.h"
#include <cstdio>

AbstractMenu* currentMenu;
bool AbstractMenu::blinkFlag = false;
Screen screen;
Screen* DisplayTask = &screen;
TFileSystemTask worker;
TFileSystemTask* FileSystemTask = &worker;
int TSDTestTask::sdInitState = 1;
uint8_t TFsBrowser::impulseDirExist = 1;
UiMock ui;
UiMock* UITask = &ui;
SharcMock sharc;
SharcMock* SharcTask = &sharc;
PresetMock currentPreset;
static unsigned confirms, restores;
void ir_cab_setter(uint32_t n) { assert(n == 0); ++confirms; }
void ir_volume1_setter(uint32_t) {}
void ir_pan1_setter(uint32_t) {}
void ir_cab_restore_finish(uint32_t n, bool success) { assert(n == 0 && success); ++restores; }

int main()
{
    AbstractMenu parent;

    {
        CabBrowserMenu menu(&parent, 0);
        menu.show();
        assert(worker.pending && screen.rows[3].empty());
        const auto started = worker.requests;
        const auto clears = screen.clears;
        menu.refresh();
        assert(screen.clears == clears);
        menu.encoderClockwise(); // no backlog during a transfer
        assert(worker.requests == started);

        worker.finish(TFileSystemTask::rpFileInvalid, fotFile, "44k.wav");
        worker.view.format = {44100,16,1,1,true};
        worker.view.fileIndex = 1;
        worker.view.fileCount = 7;
        menu.task();
        assert(screen.rows[1] == "44k.wav" && screen.rows[3] == "44,1/16-UNSUPPORTED");
        for (unsigned i=0;i<7;++i) {
            AbstractMenu::blinkRoutine(); menu.task();
            assert(screen.rows[3] == "44,1/16-UNSUPPORTED");
        }
        AbstractMenu::blinkRoutine(); menu.task();
        assert(screen.rows[3].size() == 21 && screen.rows[3].substr(15) == "1 of 7");
        worker.view.format = {};
        worker.view.fileIndex = worker.view.fileCount = 0;
        menu.encoderPressed();
        assert(worker.requests == started && sharc.writes == 0);
        menu.keyUp();
        assert(parent.returns == 1 && !worker.pending && restores == 0);
    }

    {
        CabBrowserMenu menu(&parent, 0);
        menu.show();
        worker.finish(TFileSystemTask::rpFileInvalid, fotFile, "96k.wav");
        menu.task();
        menu.encoderClockwise();
        assert(worker.pending && worker.last == TFsBrowser::bcNext);
        worker.finish(TFileSystemTask::rpFileLoaded, fotFile, "A long cabinet impulse file name.wav");
        menu.task();
        assert(screen.runningName == "A long cabinet impulse file name.wav");
        assert(sharc.writes == 3 && screen.rows[3].empty());
        menu.encoderPressed();
        assert(worker.last == TFsBrowser::bcAction && worker.pending);
        worker.finish(TFileSystemTask::rpFileSelected, fotFile, "48k.wav");
        menu.task();
        assert(confirms == 1 && parent.returns == 2);
    }

    {
        CabBrowserMenu menu(&parent, 0);
        menu.show();
        worker.finish(TFileSystemTask::rpFileLoaded, fotFile, "A.wav");
        menu.task();
        menu.encoderClockwise();
        worker.finish(TFileSystemTask::rpFileInvalid, fotFile, "Bad.wav");
        menu.task();
        menu.keyUp();
        assert(worker.pending && worker.last == TFsBrowser::bcRestoreImp);
        worker.finish(TFileSystemTask::rpFileLoaded, fotFile, "Bad.wav");
        menu.task();
        assert(restores == 1 && parent.returns == 3);
    }

    {
        CabBrowserMenu menu(&parent, 0);
        menu.show();
        worker.finish(TFileSystemTask::rpIrDspError, fotFile, "Error.wav", 2);
        menu.task();
        assert(screen.rows[3] == "DSP error: 0x02");
        const auto clears = screen.clears;

        menu.encoderClockwise();
        worker.finish(TFileSystemTask::rpIrDspError, fotFile, "Error.wav", 3);
        menu.task();
        assert(screen.rows[3] == "DSP error: 0x03" && screen.clears == clears);

        menu.encoderClockwise();
        worker.finish(TFileSystemTask::rpFileLoaded, fotFile, "Error.wav");
        menu.task();
        assert(screen.rows[3].empty() && screen.clears == clears);
    }

    std::puts("IR menu asynchronous invalid/valid/confirm/restore and DSP code PASS");
}
