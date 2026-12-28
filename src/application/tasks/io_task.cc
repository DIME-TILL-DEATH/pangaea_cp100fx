#include "io_task.h"
#include "ui_task.h"
#include "adc.h"
#include "led.h"
#include "system.h"
#include "preset.h"
#include "../periphery/panel/panel.h"

TIOTask *IOTask = nullptr;

static void refreshFxLed()
{
    if (!mainMenu) return;
    const auto& enabled = mainMenu->preselectedPresetNum() != currentPresetNumber
        ? mainMenu->selectedPresetBrief()->paramData.switches
        : currentPreset.paramData.switches;
    const bool active = enabled.eq || enabled.delay || enabled.phaser || enabled.flanger ||
        enabled.chorus || enabled.early_reflections || enabled.reverb || enabled.tremolo ||
        enabled.gate || enabled.compressor || enabled.resonance_filter;
    LED_SetState(LED_FX_RED, active ? ENABLED : DISABLED);
}

void TIOTask::Code()
{
    extern EventGroupHandle_t startEventGroup;
    xEventGroupSync(startEventGroup, EVENT_BIT_IOTASK_STARTED, EVENT_ALL_TASK_STARTED, portMAX_DELAY);
    Panel::init();
    ADC_SetState(sys_para[System::EXPR_TYPE] & 0x80);
    UserInput::Controls controls;
    constexpr uint32_t pollMs = 5;
    constexpr uint32_t ledPeriodMs = 10;
    uint32_t lastLed = 0;
    for (;;) {
        const uint32_t now = xTaskGetTickCount() * portTICK_PERIOD_MS;
        controls.update(Panel::readState(), now, sys_para[System::FSW_SPEED], *UITask);
        TEncStep step;
        while (Panel::readStep(step)) UITask->encoderEvents({0, 1, step});
        if (now - lastLed >= ledPeriodMs) {
            lastLed = now;
            refreshFxLed();
        }
        Delay(pdMS_TO_TICKS(pollMs));
    }
}
