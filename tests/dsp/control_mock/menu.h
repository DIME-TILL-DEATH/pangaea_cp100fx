#pragma once
#include "storage/nam_library.h"
#include <cassert>
#include <string>

enum { MENU_NAM_BROWSER, DSP_INDICATOR_OUT };
enum class TIndicatorType { VOL_INDICATOR_OFF };
namespace Font { enum { fntSystem, fnsNormal }; inline unsigned symbolsOnLine(int) { return 21; } }
struct AbstractMenu {
    enum TShowMode { FirstShow, ReturnShow };
    AbstractMenu* topLevelMenu;
    int m_menuType;
    bool master = false;
    static bool blinkFlag;
    static void blinkRoutine() { blinkFlag = !blinkFlag; }
    virtual void show(TShowMode) {}
    virtual void task() {}
    virtual void refresh() {}
    virtual void encoderPressed() {}
    virtual void encoderClockwise() {}
    virtual void encoderCounterClockwise() {}
    virtual void key2() { master = true; }
};
extern AbstractMenu* currentMenu;
struct Screen {
    std::string rows[4];
    void Clear() { for (auto& row : rows) row.clear(); }
    void ClearString(unsigned, unsigned row, int, unsigned) { rows[row].clear(); }
    void SetIndicator(TIndicatorType, int) {}
    void StringOut(unsigned, unsigned row, int, int, const char* text) {
        assert(row < 4);
        rows[row] += text;
        assert(rows[row].size() <= 21);
    }
};
extern Screen* DisplayTask;
struct FileWorker {
    Nam::View view = {};
    Nam::Action last = Nam::Action::Load;
    bool busy = false;
    void requestNam(Nam::Action action) { last = action; }
    bool namBusy() { return busy; }
    Nam::View namView() { return view; }
};
extern FileWorker* FileSystemTask;
struct TSDTestTask { static int sdInitState; };
