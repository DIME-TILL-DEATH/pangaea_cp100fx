#ifdef __MONO_MOD__
#include "a2fullmodulesmenu.h"
#include "nambrowsermenu.h"
#include "display_task.h"
#include "filesystem_task.h"
#include "sharc_task.h"
#include "preset.h"
#include "ir_setters.h"
#include "nam_setters.h"
#include "gate_setters.h"
#include "guimodules.h"
#include "a2fullfxmenu.h"
#include "../../../accessors/slot_parameters.h"
#include "bitmaps.h"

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
    static const char* const names[modulesCount] = {"GT", "FX1", "NAM", "IR", "FX2", "RV"};
    // Keep the existing six icons; each FX icon covers its EQ and FX group.
    // These are requested states; assignment/error status is separate.
    const uint8_t enabled[modulesCount] = {
        uint8_t(SlotParameters::enabled(SLOT_GATE)),
        uint8_t(SlotParameters::enabled(SLOT_EQ1) || SlotParameters::enabled(SLOT_FX1)),
        uint8_t(SharcTask->namEnabled()),
        uint8_t(SlotParameters::enabled(SLOT_IR)),
        uint8_t(SlotParameters::enabled(SLOT_EQ2) || SlotParameters::enabled(SLOT_FX2)),
        0
    };
    constexpr unsigned chainWidth = 3 * EFFECT_ICON_STD_WIDTH + 3 * EFFECT_ICON_BIG_WIDTH
                                  + (modulesCount - 1) * EFFECT_ICON_GAP;
    static_assert(chainWidth <= LCD_SCREEN_WIDTH, "Module icons exceed display width");
    unsigned x = (LCD_SCREEN_WIDTH - chainWidth) / 2;
    for (unsigned i = 0; i < modulesCount; ++i) {
        const uint8_t state = (i == selected && blinkFlag) ? 2 : enabled[i];
        if (drawn[i] != state) {
            DisplayTask->EffectIcon(x, 0, (uint8_t*)names[i], state);
            drawn[i] = state;
        }
        x += (names[i][2] ? EFFECT_ICON_BIG_WIDTH : EFFECT_ICON_STD_WIDTH) + EFFECT_ICON_GAP;
    }

    // The timer is the existing UI_TASK event from TIM4. Its phase also
    // drives icon blinking; use elapsed ticks for a separate CPU redraw rate.
    const uint32_t now = xTaskGetTickCount() * portTICK_PERIOD_MS;
    if (drawnCpu != -2 && now - cpuSince < 800u) return;
    cpuSince = now;
    const int cpu = SharcTask->cpuPercent();
    if (cpu == drawnCpu) return;
    char line[11] = "CPU: ";
    unsigned length = 5;
    if (cpu < 0) { line[length++] = '-'; line[length++] = '-'; }
    else if (cpu >= 1000) {
        line[length++] = '>';
        line[length++] = '9';
        line[length++] = '9';
        line[length++] = '9';
    } else {
        if (cpu >= 100) line[length++] = char('0' + cpu / 100);
        if (cpu >= 10) line[length++] = char('0' + cpu / 10 % 10);
        line[length++] = char('0' + cpu % 10);
    }
    line[length++] = '%';
    line[length] = '\0';

    const unsigned cell = Font::symbolWidth(Font::fntSystem);
    const unsigned previousLength = drawnCpu < 0 ? 8 :
        (drawnCpu >= 1000 ? 10 : (drawnCpu >= 100 ? 9 : (drawnCpu >= 10 ? 8 : 7)));
    // A longer centered string covers the old one; a shorter one needs
    // the old area erased so no residual digits remain.
    if (drawnCpu != -2 && previousLength > length)
        DisplayTask->ClearString((LCD_SCREEN_WIDTH - previousLength * cell) / 2,
                                 2, Font::fntSystem, previousLength);
    drawnCpu = cpu;
    DisplayTask->StringOut((LCD_SCREEN_WIDTH - length * cell) / 2,
                           2, Font::fntSystem, Font::fnsNormal, line);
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
    switch (selected) {
    case Gate: showChild(GuiModules::createGateMenu(this)); break;
    case Fx1: showChild(A2FullFxMenu::create(this,0)); break;
    case Nam: showChild(new NamBrowserMenu(this)); break;
    case Ir: showChild(GuiModules::createIrMenu(this)); break;
    case Fx2: showChild(A2FullFxMenu::create(this,1)); break;
    case Reverb: break; // RV is reserved until the separate reverb project is ready.
    }
}

void A2FullModulesMenu::encoderPressed()
{
    if (FileSystemTask->namBusy()) return;
    switch (selected) {
    case Gate:
        gate_on_setter(!currentPreset.paramData.switches.gate);
        break;
    case Fx1: case Fx2: {
        const uint8_t slot = selected == Fx1 ? SLOT_FX1 : SLOT_FX2;
        uint16_t type = TYPE_NONE;
        SlotParameters::get(slot,SLOT_TYPE,type);
        if (type == TYPE_NONE) { keyDown(); return; }
        SlotParameters::set({slot,type,SLOT_ENABLE},uint16_t(!SlotParameters::enabled(slot)));
        break;
    }
    case Nam:
        if (!SharcTask->namLoaded()) { keyDown(); return; }
        nam_on_setter(!SharcTask->namEnabled());
        break;
    case Ir:
        if (!currentPreset.cab1NameSize) { keyDown(); return; }
        ir_on_setter(!currentPreset.paramData.switches.cab);
        break;
    case Reverb: break;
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
