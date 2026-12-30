#pragma once
#ifdef __MONO_MOD__
#include "abstractmenu.h"

class A2FullModulesMenu : public AbstractMenu
{
public:
    explicit A2FullModulesMenu(AbstractMenu* parent);
    void show(TShowMode mode = FirstShow) override;
    void refresh() override;
    void task() override;
    void encoderPressed() override;
    void encoderClockwise() override;
    void encoderCounterClockwise() override;
    void keyDown() override;
    // Serial MONO retains the legacy Master key; no extra menu is created.
    void key2() override;
private:
    enum ModuleIndex { Gate, Fx1, Nam, Ir, Fx2, Reverb, modulesCount };
    static uint8_t selected;
    uint8_t drawn[modulesCount];
    int drawnCpu = -2;
    uint32_t cpuSince = 0;
};
#endif
