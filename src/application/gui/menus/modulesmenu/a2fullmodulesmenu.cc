#ifdef __MONO_MOD__
#include "a2fullmodulesmenu.h"
#include "nambrowsermenu.h"
#include "cabbrowsermenu.h"
#include "display_task.h"
#include "filesystem_task.h"
#include "sharc_task.h"
#include "preset.h"
#include "ir_setters.h"
#include "nam_setters.h"
#include "gate_setters.h"
#include "guimodules.h"

uint8_t A2FullModulesMenu::selected = 0;

A2FullModulesMenu::A2FullModulesMenu(AbstractMenu* parent)
{
    topLevelMenu = parent;
    m_menuType = MENU_MODULES;
}

void A2FullModulesMenu::show(TShowMode)
{
    currentMenu = this;
    DisplayTask->SetIndicator(TIndicatorType::VOL_INDICATOR_OFF, DSP_INDICATOR_OUT);
    DisplayTask->Clear();
    for (unsigned i = 0; i < modulesCount; ++i) drawn[i] = 0xff;
    drawnCpu = -2;
    restartBlinking(0);
    refresh();
}

void A2FullModulesMenu::refresh()
{
    static const char* const names[] = {"GT", "NM", "IR"};
    const uint8_t enabled[] = {uint8_t(currentPreset.paramData.switches.gate != 0),
                               uint8_t(SharcTask->namEnabled()),
                               uint8_t(currentPreset.paramData.switches.cab != 0)};
    for (unsigned i = 0; i < modulesCount; ++i) {
        const uint8_t state = (i == selected && blinkFlag) ? 2 : enabled[i];
        if (drawn[i] != state) {
            DisplayTask->EffectIcon(2 + 18*i, 0, (uint8_t*)names[i], state);
            drawn[i] = state;
        }
    }

    // The timer is the existing UI_TASK event from TIM4. Its phase also
    // drives icon blinking; use elapsed ticks for a separate CPU redraw rate.
    const uint32_t now = xTaskGetTickCount() * portTICK_PERIOD_MS;
    if (drawnCpu != -2 && now - cpuSince < 800u) return;
    cpuSince = now;
    const int cpu = SharcTask->cpuPercent();
    if (cpu == drawnCpu) return;
    drawnCpu = cpu;
    char line[] = "CPU:     %";
    if (cpu < 0) { line[7] = '-'; line[8] = '-'; }
    else if (cpu >= 1000) { line[5] = '>'; line[6] = '9'; line[7] = '9'; line[8] = '9'; }
    else {
        if (cpu >= 100) line[6] = char('0' + cpu / 100);
        if (cpu >= 10) line[7] = char('0' + cpu / 10 % 10);
        line[8] = char('0' + cpu % 10);
    }
    DisplayTask->StringOut(2, 2, Font::fntSystem, Font::fnsNormal, line);
}

void A2FullModulesMenu::task() { refresh(); }

void A2FullModulesMenu::encoderClockwise()
{
    selected = (selected + 1u) % modulesCount;
    restartBlinking(0);
    refresh();
}

void A2FullModulesMenu::encoderCounterClockwise()
{
    selected = (selected + modulesCount - 1u) % modulesCount;
    restartBlinking(0);
    refresh();
}

void A2FullModulesMenu::keyDown()
{
    if (FileSystemTask->namBusy()) return;
    restartBlinking(0);
    if (selected == 0) showChild(GuiModules::createGateMenu(this));
    else if (selected == 1) showChild(new NamBrowserMenu(this));
    else showChild(new CabBrowserMenu(this, 0));
}

void A2FullModulesMenu::encoderPressed()
{
    if (FileSystemTask->namBusy()) return;
    if (selected == 0) {
        gate_on_setter(!currentPreset.paramData.switches.gate);
    } else if (selected == 1) {
        if (!SharcTask->namLoaded()) { keyDown(); return; }
        nam_on_setter(!SharcTask->namEnabled());
    } else {
        if (!currentPreset.cab1NameSize) { keyDown(); return; }
        ir_on_setter(!currentPreset.paramData.switches.cab);
    }
    restartBlinking(0);
    refresh();
}

void A2FullModulesMenu::key2()
{
    // Match the existing NAM browser's Master shortcut on serial MONO.
    // MainMenu replaces this menu, so dispose its child before forwarding.
    if (shownChildMenu) {
        delete shownChildMenu;
        shownChildMenu = nullptr;
    }
    if (topLevelMenu) topLevelMenu->key2();
}
#endif
