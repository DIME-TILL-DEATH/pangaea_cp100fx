#include "panel.h"
#include "layout.h"
#include "../gpio.h"
#include "queue.h"

namespace Panel {
#ifndef __DEV_BOARD__
void startShiftRegister();
bool takeShiftWord(uint16_t& word);
#endif

static QueueHandle_t steps;

void init()
{
    steps = xQueueCreate(16, sizeof(TEncStep));
#ifndef __DEV_BOARD__
    startShiftRegister();
#endif
}

TUserInputState readState()
{
#ifdef __DEV_BOARD__
    TUserInputState state = directKeys(GPIO_ReadInputData(GPIOA));
#else
    TUserInputState state = {};
    uint16_t word;
    if (takeShiftWord(word)) state = serialKeys(word);
#endif
    state.fresh |= bit(Control::Encoder);
    if (!GPIO_ReadInputDataBit(pinEncButton.port, pinEncButton.pin))
        state.pressed |= bit(Control::Encoder);
    return state;
}

bool readStep(TEncStep& step)
{
    return steps && xQueueReceive(steps, &step, 0) == pdPASS;
}

void encoderIrq()
{
    if (!EXTI_GetITStatus(extiEncB.line)) return;
    EXTI_ClearITPendingBit(extiEncB.line);
    // Keep the existing falling edge and direction convention on all boards.
    if (!steps || TIM_GetFlagStatus(TIM9, TIM_FLAG_Update) != SET) return;
    TIM_ClearFlag(TIM9, TIM_FLAG_Update);
    TIM_SetCounter(TIM9, 0);
    TIM_Cmd(TIM9, ENABLE);
    const TEncStep step = GPIO_ReadInputDataBit(pinEncA.port, pinEncA.pin)
        ? ENC_COUNTERCLOCKWISE_STEP : ENC_CLOCKWISE_STEP;
    BaseType_t wake = pdFALSE;
    xQueueSendFromISR(steps, &step, &wake);
    portYIELD_FROM_ISR(wake);
}
}
