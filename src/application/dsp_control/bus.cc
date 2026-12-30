#include "backend.h"
#if CP100FX_DSP3
#include "appdefs.h"
#include "semphr.h"
#include "bus.h"
#include "../periphery/dsp_pins.h"

namespace DspBus {
static SemaphoreHandle_t edge;
static uint16_t codecConfig;
static volatile bool inFrame;
static volatile uint32_t idleRises;
static uint32_t observedRises;
static const TickType_t timeout = pdMS_TO_TICKS(4) + 1;

static bool high()
{
    return GPIO_ReadInputDataBit(pinAdspRdy.port, pinAdspRdy.pin) != Bit_RESET;
}

bool init()
{
    edge = xSemaphoreCreateBinary();
    if (!edge) return false;
    SYSCFG_EXTILineConfig(extiAdspRdy.portSource, extiAdspRdy.pinSource);
    EXTI_InitTypeDef line = {};
    line.EXTI_Line = extiAdspRdy.line;
    line.EXTI_Mode = EXTI_Mode_Interrupt;
    line.EXTI_Trigger = EXTI_Trigger_Rising_Falling;
    line.EXTI_LineCmd = ENABLE;
    EXTI_ClearITPendingBit(extiAdspRdy.line);
    EXTI_Init(&line);
    NVIC_InitTypeDef irq = {};
#ifdef __DEV_BOARD__
    irq.NVIC_IRQChannel = EXTI15_10_IRQn;
#else
    irq.NVIC_IRQChannel = EXTI9_5_IRQn;
#endif
    irq.NVIC_IRQChannelPreemptionPriority = configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY;
    irq.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&irq);
    return true;
}

void readyIrq()
{
    if (!edge || EXTI_GetITStatus(extiAdspRdy.line) == RESET) return;
    EXTI_ClearITPendingBit(extiAdspRdy.line);
    // A grant can stay high after CS rises. Only count events outside
    // the entire transfer, including its return-to-idle handshake.
    if (!inFrame && high()) ++idleRises;
    BaseType_t wake = pdFALSE;
    xSemaphoreGiveFromISR(edge, &wake);
    portYIELD_FROM_ISR(wake);
}

bool audioReady()
{
    const uint32_t rises = idleRises;
    const bool ready = !high() && rises == observedRises;
    observedRises = rises;
    // Leave SPI2 disabled while the DSP is absent or restarting.
    if (!ready) SPI2->CR1 &= ~SPI_CR1_SPE;
    else if (!(SPI2->CR1 & SPI_CR1_SPE)) SPI2->CR1 |= SPI_CR1_SPE;
    return ready;
}

bool waitSignal(bool level)
{
    const TickType_t start = xTaskGetTickCount();
    // A long bulk write may be CRC-checked and unpacked under continuous
    // audio ISR preemption before READY returns low. This is a failure
    // bound, not an added delay on successful transactions.
    const TickType_t limit = level ? timeout : pdMS_TO_TICKS(20) + 1;
    while (high() != level) {
        const TickType_t elapsed = xTaskGetTickCount() - start;
        if (elapsed >= limit) return false;
        // A stale event may wake us, only the held pin level advances a phase.
        xSemaphoreTake(edge, limit - elapsed);
    }
    return true;
}

static bool waitSpi(uint16_t mask, uint16_t expected)
{
    const TickType_t start = xTaskGetTickCount();
    for (;;) {
        const uint16_t status = SPI2->SR;
        if (status & (SPI_SR_OVR | SPI_SR_MODF)) return false;
        if ((status & mask) == expected) return true;
        if (xTaskGetTickCount() - start >= timeout) return false;
    }
}

bool begin()
{
    if (high() || idleRises != observedRises || !waitSpi(SPI_SR_BSY, 0)) return false;
    codecConfig = SPI2->CR1;
    SPI2->CR1 = codecConfig & ~SPI_CR1_SPE;
    // Mode 3, 8-bit, two lines, software NSS. APB1/2 = 21 MHz at APB1=42 MHz.
    const uint16_t mode = SPI_CR1_MSTR | SPI_CR1_SSM | SPI_CR1_SSI |
        SPI_CR1_CPOL | SPI_CR1_CPHA | SPI_BaudRatePrescaler_2;
    SPI2->CR1 = mode;
    (void)SPI2->DR;
    (void)SPI2->SR;
    SPI2->CR1 = mode | SPI_CR1_SPE;
    inFrame = true;
    dspSelectOutput(true);
    GPIO_ResetBits(pinAdspCs.port, pinAdspCs.pin);
    return true;
}

bool exchange(uint8_t tx, uint8_t& rx)
{
    if (!waitSpi(SPI_SR_TXE, SPI_SR_TXE)) return false;
    SPI2->DR = tx;
    if (!waitSpi(SPI_SR_RXNE, SPI_SR_RXNE)) return false;
    rx = static_cast<uint8_t>(SPI2->DR);
    return true;
}

bool release()
{
    const bool idle = waitSpi(SPI_SR_TXE | SPI_SR_BSY, SPI_SR_TXE);
    GPIO_SetBits(pinAdspCs.port, pinAdspCs.pin);
    dspSelectOutput(false);
    return idle;
}

void end()
{
    SPI2->CR1 &= ~SPI_CR1_SPE;
    (void)SPI2->DR;
    (void)SPI2->SR;
    SPI2->CR1 = codecConfig & ~SPI_CR1_SPE;
    if (!high()) SPI2->CR1 = codecConfig;
    inFrame = false;
}
}
#endif
