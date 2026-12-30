#pragma once
#include <cassert>
#include <cstdint>
#include <cstring>
#include <string>

namespace kgp_sdk_libc { using std::memcpy; using std::strcmp; using std::strlen; }

enum { MENU_CABBROWSER, DSP_INDICATOR_OUT };
enum class TIndicatorType { VOL_INDICATOR_OFF };
namespace Font { enum { fntSystem, fnsNormal }; inline unsigned symbolsOnLine(int) { return 21; } }

#define _MAX_LFN 255
inline unsigned symbolsOnLine(int) { return 21; }
struct StringOutParam;
struct AbstractMenu {
    StringOutParam* running = nullptr;
    enum TShowMode { FirstShow, ReturnShow };
    virtual ~AbstractMenu() = default;
    virtual void show(TShowMode) {}
    virtual void task() {}
    virtual void refresh() {}
    virtual void encoderPressed() {}
    virtual void encoderClockwise() {}
    virtual void encoderCounterClockwise() {}
    virtual void keyUp() {}
    void returnFromChildMenu() { ++returns; }
    AbstractMenu* topLevelMenu = nullptr;
    int m_menuType = 0;
    unsigned returns = 0;
    static bool blinkFlag;
    static void blinkRoutine() { blinkFlag = !blinkFlag; }
};
extern AbstractMenu* currentMenu;

struct Screen {
    std::string rows[4], runningName;
    unsigned clears = 0;
    void Clear() { ++clears; for (auto& row : rows) row.clear(); }
    void SetIndicator(TIndicatorType, int) {}
    void ClearString(unsigned, unsigned row, int, unsigned) { rows[row].clear(); }
    void StringOut(unsigned, unsigned row, int, int, const char* value) {
        assert(row < 4);
        rows[row] = value;
    }
    void StringOut(unsigned x, unsigned row, int font, int state, const uint8_t* value) {
        StringOut(x, row, font, state, reinterpret_cast<const char*>(value));
    }
};
extern Screen* DisplayTask;
struct StringOutParam {
    const char* name;
    unsigned row = 1;
    bool active = false;
    explicit StringOutParam(const char* s): name(s) {}
    void setDisplayPosition(unsigned) {}
    void setRunning(bool on, AbstractMenu* owner) { active=on; owner->running=on?this:nullptr; }
    void printParam(unsigned y) { row=y; if(!active) DisplayTask->rows[row]=name; }
    void resetRunning() { DisplayTask->runningName=name; DisplayTask->rows[row]=std::string(name).substr(0,20); }
};

enum fs_object_type_t { fotFile, fotDir, fotUnknown };
struct TFsBrowser {
    enum browse_command_t { bcLoadImp, bcAction, bcPrev, bcNext, bcRestoreImp };
    static uint8_t impulseDirExist;
};
struct TFileSystemTask {
    enum TResponseType { rpFileLoaded, rpFileInvalid, rpFileSelected, rpDirSelected,
                         rpIrLinkError, rpIrDspError, rpIrTimeout };
    struct IrView {
        TResponseType response = rpFileInvalid;
        unsigned fileIndex = 0, fileCount = 0;
        struct { uint32_t sampleRate; uint16_t bits, channels, encoding; bool unsupported; } format{};
        int dspError = -1;
        fs_object_type_t type = fotUnknown;
        char directory[_MAX_LFN+1] = {};
        char name[_MAX_LFN+1] = {};
    };
    IrView view;
    TFsBrowser::browse_command_t last = TFsBrowser::bcLoadImp;
    bool pending = false, ready = false;
    unsigned requests = 0;
    bool requestIr(TFsBrowser::browse_command_t action) {
        if (pending || ready) return false;
        last = action;
        ++requests;
        pending = true;
        return true;
    }
    bool takeIrResponse(IrView& dest) {
        if (!ready) return false;
        dest = view;
        ready = false;
        return true;
    }
    bool irResponseReady() const { return ready; }
    void abandonIrResponse() { ready = pending = false; }
    void finish(TResponseType result, fs_object_type_t type, const char* name, int error = -1) {
        assert(pending);
        view.response = result;
        view.dspError = error;
        view.type = type;
        std::strcpy(view.directory, "/IMPULSE");
        std::strcpy(view.name, name);
        pending = false;
        ready = true;
    }
};
extern TFileSystemTask* FileSystemTask;
struct TSDTestTask { static int sdInitState; };

struct UiMock { void Delay(unsigned) { assert(false && "unexpected UI delay"); } };
extern UiMock* UITask;
enum { DSP_ADDRESS_CAB, IR_VOLUME1_POS, IR_PAN1_POS, DSP_ADDRESS_MODULES_ENABLE, ENABLE_CAB };
struct SharcMock {
    unsigned writes = 0;
    void setParameter(int, int, uint8_t) { ++writes; }
};
extern SharcMock* SharcTask;
struct PresetMock {
    struct {
        struct { uint8_t volume = 127, pan = 63; } cab1;
    } paramData;
};
extern PresetMock currentPreset;
void ir_cab_setter(uint32_t);
void ir_volume1_setter(uint32_t);
void ir_pan1_setter(uint32_t);
void ir_cab_restore_finish(uint32_t, bool);
