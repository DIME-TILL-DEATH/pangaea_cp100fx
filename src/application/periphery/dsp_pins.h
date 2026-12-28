#pragma once
#include "gpio.h"

#ifdef __DEV_BOARD__
// PN_EB_V1A: READY=PC15, RESET_DSP=PC0, ADSP_CS=PB14.
static const TControlPin pinAdspRdy = {GPIOC, GPIO_Pin_15};
static const TExtiLine extiAdspRdy = {EXTI_PortSourceGPIOC, EXTI_PinSource15, EXTI_Line15};
static const TControlPin pinAdspReset = {GPIOC, GPIO_Pin_0};
static const TControlPin pinAdspCs = {GPIOB, GPIO_Pin_14};
#else
static const TControlPin pinAdspRdy = {GPIOB, GPIO_Pin_9};
static const TExtiLine extiAdspRdy = {EXTI_PortSourceGPIOB, EXTI_PinSource9, EXTI_Line9};
static const TControlPin pinAdspReset = {GPIOA, GPIO_Pin_0};
static const TControlPin pinAdspCs = {GPIOA, GPIO_Pin_1};
#endif

#ifdef __MONO_MOD__
// DPI_P05 is driven by SPI_FLG0 during boot. Drive it only during runtime frames.
inline void dspSelectOutput(bool output)
{
    GPIO_InitTypeDef gpio = {};
    gpio.GPIO_Pin = pinAdspCs.pin;
    gpio.GPIO_Mode = output ? GPIO_Mode_OUT : GPIO_Mode_IN;
    gpio.GPIO_Speed = GPIO_High_Speed;
    gpio.GPIO_OType = GPIO_OType_PP;
    gpio.GPIO_PuPd = GPIO_PuPd_UP;
    GPIO_Init(pinAdspCs.port, &gpio);
}
#endif
