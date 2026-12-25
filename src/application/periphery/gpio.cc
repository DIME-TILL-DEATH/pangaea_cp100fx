#include "gpio.h"
#ifdef __MONO_MOD__
#include "../dsp_control/bus.h"
#endif

#include "periphery.h"

#include "system.h"

#include "io_task.h"
#include "sdtest_task.h"

#ifdef __DEV_BOARD__
	// PN_EB_V1A: encoder A/B/button are PC4/PC5/PC6.
	TControlPin pinEncA = {GPIOC, GPIO_Pin_4};
	TControlPin pinEncB = {GPIOC, GPIO_Pin_5};
	TControlPin pinEncButton = {GPIOC, GPIO_Pin_6};

	TExtiLine extiEncA = {EXTI_PortSourceGPIOC, EXTI_PinSource4, EXTI_Line4};
	TExtiLine extiEncB = {EXTI_PortSourceGPIOC, EXTI_PinSource5, EXTI_Line5};
	TExtiLine extiEncButton = {EXTI_PortSourceGPIOC, EXTI_PinSource6, EXTI_Line6};
#else
	TControlPin pinEncA = {GPIOC, GPIO_Pin_13};
	TControlPin pinEncB = {GPIOC, GPIO_Pin_14};
	TControlPin pinEncButton = {GPIOC, GPIO_Pin_15};

	TExtiLine extiEncA = {EXTI_PortSourceGPIOC, EXTI_PinSource13, EXTI_Line13};
	TExtiLine extiEncB = {EXTI_PortSourceGPIOC, EXTI_PinSource14, EXTI_Line14};
	TExtiLine extiEncButton = {EXTI_PortSourceGPIOC, EXTI_PinSource15, EXTI_Line15};
#endif

TControlPin pinSdDetect = {GPIOA, GPIO_Pin_8};
TExtiLine extiSdDetect = {EXTI_PortSourceGPIOA, EXTI_PinSource8, EXTI_Line8};

TControlPin pinSerTx = {GPIOB, GPIO_Pin_10};
TControlPin pinSerCk = {GPIOB, GPIO_Pin_12};

void HW_GpioInit()
{
	RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOA|RCC_AHB1Periph_GPIOB|RCC_AHB1Periph_GPIOC, ENABLE);
	RCC_APB2PeriphClockCmd(RCC_APB2Periph_SYSCFG, ENABLE);

	GPIO_InitTypeDef GPIO_InitStructure;
	GPIO_InitStructure.GPIO_Speed = GPIO_High_Speed;
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IN;
	GPIO_InitStructure.GPIO_OType = GPIO_OType_PP;
	GPIO_InitStructure.GPIO_PuPd = GPIO_PuPd_UP;

	GPIO_InitStructure.GPIO_Pin = pinSdDetect.pin;
#ifdef __DEV_BOARD__
    // PN_EB_V1A SB2..SB5 are active low. PA4 remains flash CS.
    GPIO_InitStructure.GPIO_Pin |= GPIO_Pin_0 | GPIO_Pin_1 | GPIO_Pin_2 | GPIO_Pin_3;
#endif
	GPIO_Init(GPIOA, &GPIO_InitStructure);

	GPIO_InitStructure.GPIO_Pin = pinEncA.pin | pinEncB.pin | pinEncButton.pin; // Encoder
	GPIO_Init(GPIOC, &GPIO_InitStructure);

	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_OUT;

#ifndef __DEV_BOARD__ // PC4 and PC5 must stay encoder inputs on the bench.
	GPIO_SetBits(GPIOC, GPIO_Pin_4);
	GPIO_ResetBits(GPIOC, GPIO_Pin_5);
	GPIO_InitStructure.GPIO_Pin = GPIO_Pin_4|GPIO_Pin_5; // Key_reg_sc | LED4 green |
	GPIO_Init(GPIOC, &GPIO_InitStructure);

#endif
	GPIO_ResetBits(GPIOB, GPIO_Pin_11);
	GPIO_InitStructure.GPIO_Pin = GPIO_Pin_11; // LED3 green
	GPIO_Init(GPIOB, &GPIO_InitStructure);

#ifndef __DEV_BOARD__
	GPIO_ResetBits(GPIOB, GPIO_Pin_14);
	GPIO_InitStructure.GPIO_Pin = GPIO_Pin_14; // LED4 red
	GPIO_Init(GPIOB, &GPIO_InitStructure);
#endif

    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_15; // I2S3 WS
#ifndef __DEV_BOARD__
    GPIO_InitStructure.GPIO_Pin |= GPIO_Pin_3 | GPIO_Pin_4; // USART2 keys
#endif
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF;
	GPIO_Init(GPIOA, &GPIO_InitStructure);

	GPIO_InitStructure.GPIO_Pin = GPIO_Pin_3|GPIO_Pin_4|GPIO_Pin_5|GPIO_Pin_6|GPIO_Pin_7|GPIO_Pin_13;
	// I2S3sclk      I2S3ext_sd    I2S3_sd      MIDI_out      MIDI_in      SPI2_clk
	GPIO_Init(GPIOB, &GPIO_InitStructure);

	GPIO_InitStructure.GPIO_Pin = GPIO_Pin_2|GPIO_Pin_3; // SPI2
	GPIO_Init(GPIOC, &GPIO_InitStructure);

	GPIO_PinAFConfig(GPIOB, GPIO_PinSource13, GPIO_AF_SPI2);
	GPIO_PinAFConfig(GPIOC, GPIO_PinSource2, GPIO_AF_SPI2);
	GPIO_PinAFConfig(GPIOC, GPIO_PinSource3, GPIO_AF_SPI2);

	GPIO_PinAFConfig(GPIOB, GPIO_PinSource3, GPIO_AF_SPI3);
	GPIO_PinAFConfig(GPIOB, GPIO_PinSource5, GPIO_AF_SPI3);
	GPIO_PinAFConfig(GPIOA, GPIO_PinSource15, GPIO_AF_SPI3);

	GPIO_PinAFConfig(GPIOB, GPIO_PinSource6, GPIO_AF_USART1);
	GPIO_PinAFConfig(GPIOB, GPIO_PinSource7, GPIO_AF_USART1);
#ifndef __DEV_BOARD__
	GPIO_PinAFConfig(GPIOA, GPIO_PinSource3, GPIO_AF_USART2);
	GPIO_PinAFConfig(GPIOA, GPIO_PinSource4, GPIO_AF_USART2);
#endif

	GPIO_PinAFConfig(GPIOB, GPIO_PinSource4, GPIO_AF_I2S3ext);

#ifdef __DEV_BOARD__
	// PC7 is connected to AK4621 MCLKI on PN_EB_V1A. Keep it input/Hi-Z:
	// SHARC DAI_P08 supplies MCLK through the XP2 header jumper.
	GPIO_InitStructure.GPIO_Pin = GPIO_Pin_7;
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IN;
	GPIO_InitStructure.GPIO_PuPd = GPIO_PuPd_NOPULL;
	GPIO_Init(GPIOC, &GPIO_InitStructure);
#endif
}

void HW_ExtiInit()
{
	RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOA|RCC_AHB1Periph_GPIOB|RCC_AHB1Periph_GPIOC, ENABLE);
	RCC_APB2PeriphClockCmd(RCC_APB2Periph_SYSCFG, ENABLE);

	EXTI_InitTypeDef EXTI_InitStruct;


	SYSCFG_EXTILineConfig(extiEncA.portSource, extiEncA.pinSource);
	SYSCFG_EXTILineConfig(extiEncB.portSource, extiEncB.pinSource);
#ifndef __DEV_BOARD__
	SYSCFG_EXTILineConfig(EXTI_PortSourceGPIOC, EXTI_PinSource15);
#endif

	EXTI_InitStruct.EXTI_Mode = EXTI_Mode_Interrupt;
	EXTI_InitStruct.EXTI_Trigger = EXTI_Trigger_Falling;
	EXTI_InitStruct.EXTI_LineCmd = ENABLE;

	EXTI_InitStruct.EXTI_Line = extiEncB.line;
	EXTI_Init(&EXTI_InitStruct);

#ifndef __DEV_BOARD__
    EXTI_InitStruct.EXTI_Line = extiEncButton.line;
    EXTI_Init(&EXTI_InitStruct);
#endif

	SYSCFG_EXTILineConfig(extiSdDetect.portSource, extiSdDetect.pinSource);
	EXTI_InitStruct.EXTI_Trigger = EXTI_Trigger_Rising_Falling;
	EXTI_InitStruct.EXTI_Line = extiSdDetect.line;
	EXTI_Init(&EXTI_InitStruct);

	NVIC_InitTypeDef NVIC_InitStructure = {};
	NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE;

#ifdef __DEV_BOARD__
	NVIC_InitStructure.NVIC_IRQChannel = EXTI9_5_IRQn;
	NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = NVIC_PRIORITY_ENCODER_READ;
	NVIC_Init(&NVIC_InitStructure);
#else
	NVIC_InitStructure.NVIC_IRQChannel = EXTI15_10_IRQn;
	NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = NVIC_PRIORITY_ENCODER_READ;
	NVIC_Init(&NVIC_InitStructure);
#endif
}

void HW_AdcPinInit()
{
#ifndef __DEV_BOARD__ // PC0 belongs to RESET_DSP on this board.
	GPIO_InitTypeDef GPIO_InitStructure;
	GPIO_InitStructure.GPIO_Speed = GPIO_High_Speed;
	GPIO_InitStructure.GPIO_OType = GPIO_OType_PP;
	GPIO_InitStructure.GPIO_PuPd = GPIO_PuPd_UP;

	if(sys_para[System::EXPR_TYPE] & 1)
	{
		GPIO_InitStructure.GPIO_Mode = GPIO_Mode_OUT;
		GPIO_InitStructure.GPIO_Pin = GPIO_Pin_1;
		GPIO_Init(GPIOC, &GPIO_InitStructure);
		GPIO_SetBits(GPIOC, GPIO_Pin_1);

		GPIO_InitStructure.GPIO_Speed = GPIO_Low_Speed;
		GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AN;
		GPIO_InitStructure.GPIO_Pin = GPIO_Pin_0;
		GPIO_Init(GPIOC, &GPIO_InitStructure);
	}
	else
	{
		GPIO_InitStructure.GPIO_Mode = GPIO_Mode_OUT;
		GPIO_InitStructure.GPIO_Pin = GPIO_Pin_0;
		GPIO_Init(GPIOC, &GPIO_InitStructure);
		GPIO_SetBits(GPIOC, GPIO_Pin_0);

		GPIO_InitStructure.GPIO_Speed = GPIO_Low_Speed;
		GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AN;
		GPIO_InitStructure.GPIO_Pin = GPIO_Pin_1;
		GPIO_Init(GPIOC, &GPIO_InitStructure);
	}
#endif
}

void HW_PinUsbInit()
{
	GPIO_InitTypeDef GPIO_InitStructure;
	RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOA, ENABLE);
	GPIO_InitStructure.GPIO_OType = GPIO_OType_PP;
	GPIO_InitStructure.GPIO_PuPd = GPIO_PuPd_DOWN; //GPIO_PuPd_NOPULL;
	GPIO_InitStructure.GPIO_Speed = GPIO_Low_Speed;
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IN;
	GPIO_InitStructure.GPIO_Pin = GPIO_Pin_9;
	GPIO_Init(GPIOA, &GPIO_InitStructure);
}

void HW_PinUsbDrop()
{
	GPIO_InitTypeDef GPIO_InitStructure;

	GPIO_InitStructure.GPIO_Pin = GPIO_Pin_9;
	GPIO_InitStructure.GPIO_Speed = GPIO_High_Speed;
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_OUT;
	GPIO_InitStructure.GPIO_OType = GPIO_OType_PP;
	GPIO_InitStructure.GPIO_PuPd = GPIO_PuPd_DOWN;

	GPIO_Init(GPIOA, &GPIO_InitStructure);
	GPIO_ResetBits(GPIOA, GPIO_Pin_9);
}

void HW_PortBConf(uint8_t mode)
{
	GPIO_InitTypeDef GPIO_InitStructure;
	GPIO_StructInit(&GPIO_InitStructure);
	GPIO_InitStructure.GPIO_OType = GPIO_OType_PP;
	GPIO_InitStructure.GPIO_PuPd = GPIO_PuPd_UP; // GPIO_PuPd_NOPULL in stereop
	GPIO_InitStructure.GPIO_Speed = GPIO_High_Speed;
	if(mode)
	{
		GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF;  //sd | clk
		GPIO_InitStructure.GPIO_Pin = pinSerTx.pin | pinSerCk.pin;
		GPIO_Init(GPIOB, &GPIO_InitStructure);

		GPIO_PinAFConfig(GPIOB, GPIO_PinSource10, GPIO_AF_USART3);
		GPIO_PinAFConfig(GPIOB, GPIO_PinSource12, GPIO_AF_USART3);
	}
	else
	{
		GPIO_InitStructure.GPIO_Mode = GPIO_Mode_OUT;  //sd | clk
		GPIO_InitStructure.GPIO_Pin = pinSerTx.pin | pinSerCk.pin;
		GPIO_Init(GPIOB, &GPIO_InitStructure);
	}
}

//======================================ISR=============================
extern "C" void EXTI9_5_IRQHandler()
{
	if(EXTI_GetITStatus(extiSdDetect.line))
	{
		EXTI_ClearITPendingBit(extiSdDetect.line);

		if(SDTestTask) SDTestTask->Give();
	}

#if defined(__MONO_MOD__) && !defined(__DEV_BOARD__)
    DspBus::readyIrq();
#else
    ISR_encoder_read();
#endif
}

extern "C" void EXTI15_10_IRQHandler()
{
#ifdef __DEV_BOARD__
    DspBus::readyIrq();
#else
#ifdef __STEREO_MOD__
    if (EXTI_GetITStatus(extiSdDetect.line)) {
        EXTI_ClearITPendingBit(extiSdDetect.line);
        if (SDTestTask) SDTestTask->Give();
    }
#endif
    ISR_encoder_read();
#endif
}
