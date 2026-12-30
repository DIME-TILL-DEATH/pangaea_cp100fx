#pragma once
#include <stdint.h>
#include <cassert>
#include <string>

constexpr unsigned LCD_SCREEN_WIDTH = 128;
constexpr unsigned portTICK_PERIOD_MS = 1;
constexpr int MENU_ABSTRACT = 255, ICON_NONE = 0, DSP_NOT_USED = 255, NOT_SEND_POS = 255;
namespace Font {
enum { fntSystem, fnsNormal };
inline unsigned symbolWidth(int) { return 6; }
}
struct Display {
    std::string lines[4];
    void StringOut(unsigned x, unsigned y, int, int, const char* text) {
        assert(y < 4 && x + std::string(text).size()*6 <= LCD_SCREEN_WIDTH);
        lines[y] = text;
    }
    void StringOut(unsigned x, unsigned y, int a, int b, uint8_t* text) {
        StringOut(x,y,a,b,reinterpret_cast<const char*>(text));
    }
    void ClearString(unsigned, unsigned y, int, unsigned) { lines[y].clear(); }
};
extern Display* DisplayTask;
struct Sharc { int cpu = -1; int cpuPercent() const { return cpu; } };
extern Sharc* SharcTask;
extern uint32_t ticks;
inline uint32_t xTaskGetTickCount() { return ticks; }
struct TParamDescriptor {
    void* ptr; const char* handlerStr; int dspAddress; uint8_t dspPosition;
    const char* name; void (*setterHandler)(uint32_t);
};
class AbstractMenu {
public:
    enum TShowMode { FirstShow, ReturnShow };
    virtual ~AbstractMenu() { delete child; }
    virtual void show(TShowMode = FirstShow) {}
    virtual void refresh() {}
    virtual void task() {}
    virtual void keyDown() {}
    void restartBlinking(int) {}
    void showChild(AbstractMenu* p) { delete child; child = p; p->show(); }
    AbstractMenu* child = nullptr;
};
class BaseParam {
public:
    virtual ~BaseParam() = default;
    virtual void increaseParam() = 0;
    virtual void decreaseParam() = 0;
    virtual void setData() = 0;
    virtual void printParam(uint8_t) = 0;
};
class CustomParam : public BaseParam {
    TParamDescriptor* desc;
public:
    enum TDisplayType { Custom };
    CustomParam(TDisplayType, TParamDescriptor* d) : desc(d) {}
    void (*increaseCallback)(void*) = nullptr;
    void (*decreaseCallback)(void*) = nullptr;
    void (*printCallback)(void*) = nullptr;
    uint32_t (*valueCallback)(void*) = nullptr;
    void (*setToDspCallback)(void*) = nullptr;
    void increaseParam() override { increaseCallback(desc->ptr); }
    void decreaseParam() override { decreaseCallback(desc->ptr); }
    void setData() override { assert(setToDspCallback); setToDspCallback(desc->ptr); }
    void printParam(uint8_t) override { printCallback(desc->ptr); }
};
// Only the existing ParamListMenu selection/edit callback contract is mocked.
class ParamListMenu : public AbstractMenu {
    BaseParam* params[2]{};
    bool editing = false;
    uint8_t paramCount = 0;
protected:
    uint8_t m_currentParamNum = 0;
public:
    ParamListMenu(AbstractMenu*, int) {}
    ~ParamListMenu() override { for (auto p : params) delete p; }
    void setIcon(bool, int) {}
    void setParams(BaseParam** p, uint8_t count) {
        assert(count >= 1 && count <= 2); paramCount=count;
        for (unsigned i=0;i<count;++i) params[i]=p[i];
    }
    void show(TShowMode mode = FirstShow) override {
        if (mode == FirstShow) { m_currentParamNum = 0; editing = false; }
        refresh();
    }
    void refresh() override { for (uint8_t i=0;i<paramCount;++i) params[i]->printParam(i); }
    void encoderPressed() { editing = !editing; }
    void encoderClockwise() {
        if (!editing) { if (m_currentParamNum + 1 < paramCount) ++m_currentParamNum; return; }
        params[m_currentParamNum]->increaseParam(); params[m_currentParamNum]->setData();
        params[m_currentParamNum]->printParam(m_currentParamNum);
    }
    void encoderCounterClockwise() {
        if (!editing) { if (m_currentParamNum) --m_currentParamNum; return; }
        params[m_currentParamNum]->decreaseParam(); params[m_currentParamNum]->setData();
        params[m_currentParamNum]->printParam(m_currentParamNum);
    }
};
