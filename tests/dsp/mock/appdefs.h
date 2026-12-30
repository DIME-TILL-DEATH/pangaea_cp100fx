#pragma once
#include <stdint.h>
#include <cassert>
struct GPIO_TypeDef {};
extern GPIO_TypeDef ports[3];
#define GPIOA (&ports[0])
#define GPIOB (&ports[1])
#define GPIOC (&ports[2])
struct GPIO_InitTypeDef { unsigned GPIO_Pin, GPIO_Mode, GPIO_Speed, GPIO_OType, GPIO_PuPd; };
using TickType_t = uint32_t;
using BaseType_t = int;
struct Spi { volatile uint16_t CR1, SR, DR; };
extern Spi *SPI2;
extern TickType_t tick;
extern bool readyHigh, selected, pending;
enum {
    SPI_SR_RXNE=1, SPI_SR_TXE=2, SPI_SR_BSY=128, SPI_SR_MODF=32, SPI_SR_OVR=64,
    SPI_CR1_SPE=64, SPI_CR1_CPOL=2, SPI_CR1_CPHA=1, SPI_CR1_SSM=512, SPI_CR1_SSI=256,
    SPI_CR1_MSTR=4, SPI_BaudRatePrescaler_2=0, SPI_BaudRatePrescaler_16=24,
    GPIO_Pin_0, GPIO_Pin_1, GPIO_Pin_9, GPIO_Mode_IN, GPIO_Mode_OUT, GPIO_High_Speed,
    GPIO_OType_PP, GPIO_PuPd_UP, EXTI_PortSourceGPIOB, EXTI_PinSource9, EXTI_Line9, EXTI9_5_IRQn, GPIO_Pin_11, GPIO_Pin_15, GPIO_Pin_14, EXTI_PortSourceGPIOC, EXTI_PinSource15,
    EXTI_Line15, EXTI_Mode_Interrupt, EXTI_Trigger_Rising_Falling, EXTI15_10_IRQn,
    configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY=5, ENABLE=1, RESET=0, Bit_RESET=0,
    pdFALSE=0
};
struct EXTI_InitTypeDef { int EXTI_Line, EXTI_Mode, EXTI_Trigger, EXTI_LineCmd; };
struct NVIC_InitTypeDef {
    int NVIC_IRQChannel, NVIC_IRQChannelPreemptionPriority, NVIC_IRQChannelCmd;
};
inline TickType_t xTaskGetTickCount() { return tick++; }
inline TickType_t pdMS_TO_TICKS(unsigned t) { return t; }
#ifdef __DEV_BOARD__
#define CS_PORT GPIOB
#define READY_PORT GPIOC
constexpr int cs = GPIO_Pin_14, ready = GPIO_Pin_15;
#else
#define CS_PORT GPIOA
#define READY_PORT GPIOB
constexpr int cs = GPIO_Pin_1, ready = GPIO_Pin_9;
#endif
extern bool driving;
inline bool GPIO_ReadInputDataBit(GPIO_TypeDef *port,int pin)
{
    assert(port == READY_PORT && pin == ready);
    return readyHigh;
}
inline void GPIO_ResetBits(GPIO_TypeDef *port,int pin)
{
    if (port == CS_PORT && pin == cs) { assert(driving); selected = true; }
}
inline void GPIO_SetBits(GPIO_TypeDef *port,int pin)
{
    if (port == CS_PORT && pin == cs) selected = false;
}
inline void GPIO_Init(GPIO_TypeDef *port, GPIO_InitTypeDef *gpio)
{
    assert(port == CS_PORT && gpio->GPIO_Pin == cs && gpio->GPIO_PuPd == GPIO_PuPd_UP);
    driving = gpio->GPIO_Mode == GPIO_Mode_OUT;
}
inline void SYSCFG_EXTILineConfig(int source,int pin)
{
#ifdef __DEV_BOARD__
    assert(source == EXTI_PortSourceGPIOC && pin == EXTI_PinSource15);
#else
    assert(source == EXTI_PortSourceGPIOB && pin == EXTI_PinSource9);
#endif
}
inline void EXTI_ClearITPendingBit(int) { pending = false; }
inline bool EXTI_GetITStatus(int) { return pending; }
inline void EXTI_Init(EXTI_InitTypeDef*) {}
inline void NVIC_Init(NVIC_InitTypeDef*) {}
inline void portYIELD_FROM_ISR(int) {}
