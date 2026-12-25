#pragma once
#include <stdint.h>
using TickType_t = uint32_t;
using BaseType_t = int;
struct Spi { volatile uint16_t CR1, SR, DR; };
extern Spi *SPI2;
extern TickType_t tick;
extern bool pc15, selected, pending;
enum {
    SPI_SR_RXNE=1, SPI_SR_TXE=2, SPI_SR_BSY=128, SPI_SR_MODF=32, SPI_SR_OVR=64,
    SPI_CR1_SPE=64, SPI_CR1_CPOL=2, SPI_CR1_CPHA=1, SPI_CR1_SSM=512, SPI_CR1_SSI=256,
    SPI_CR1_MSTR=4, SPI_BaudRatePrescaler_16=24,
    GPIOC, GPIOB, GPIO_Pin_11, GPIO_Pin_15, GPIO_Pin_14, EXTI_PortSourceGPIOC, EXTI_PinSource15,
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
inline bool GPIO_ReadInputDataBit(int,int) { return pc15; }
inline void GPIO_ResetBits(int,int pin) { if (pin == GPIO_Pin_14) selected = true; }
inline void GPIO_SetBits(int,int pin) { if (pin == GPIO_Pin_14) selected = false; }
inline void SYSCFG_EXTILineConfig(int,int) {}
inline void EXTI_ClearITPendingBit(int) { pending = false; }
inline bool EXTI_GetITStatus(int) { return pending; }
inline void EXTI_Init(EXTI_InitTypeDef*) {}
inline void NVIC_Init(NVIC_InitTypeDef*) {}
inline void portYIELD_FROM_ISR(int) {}
