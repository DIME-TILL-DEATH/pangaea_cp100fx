#pragma once
#ifdef __MONO_MOD__
#include "abstractmenu.h"
#include "../../../dsp_control/nam_transfer.h"

class NamBrowserMenu : public AbstractMenu {
public:
    explicit NamBrowserMenu(AbstractMenu* parent);
    void show(TShowMode mode = FirstShow) override;
    void refresh() override;
    void task() override;
    void encoderPressed() override;
    void encoderClockwise() override;
    void encoderCounterClockwise() override;
    void key2() override;
private:
    Nam::Result lastState = Nam::Result::NoCard;
    unsigned lastPercent = 0;
    unsigned lastRevision = 0;
    bool wasBusy = false;
    bool hadCard = false;
};
#endif
