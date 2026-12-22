#include "codec.h"

#include "gpio.h"
#include "periphery.h"

#ifdef __DEV_BOARD__
	// PN_EB_V1A: AK4621 PDN=PB8 and CS=PB9.
	TControlPin pinCodecPdn = {GPIOB, GPIO_Pin_8};
	TControlPin pinCodecCs = {GPIOB, GPIO_Pin_9};
#else
	TControlPin pinCodecPdn = {GPIOA, GPIO_Pin_10};
	TControlPin pinCodecCs = {GPIOC, GPIO_Pin_7};
#endif

void CODEC_Init()
{
	RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOA | RCC_AHB1Periph_GPIOB | RCC_AHB1Periph_GPIOC, ENABLE);
	RCC_APB2PeriphClockCmd(RCC_APB2Periph_SYSCFG, ENABLE);

	GPIO_InitTypeDef GPIO_InitStructure;
	GPIO_InitStructure.GPIO_Pin = pinCodecPdn.pin;
	GPIO_InitStructure.GPIO_Speed = GPIO_High_Speed;
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_OUT;
	GPIO_InitStructure.GPIO_OType = GPIO_OType_PP;
	GPIO_InitStructure.GPIO_PuPd = GPIO_PuPd_UP;
	GPIO_Init(pinCodecPdn.port, &GPIO_InitStructure);

	GPIO_InitStructure.GPIO_Pin = pinCodecCs.pin;
	GPIO_Init(pinCodecCs.port, &GPIO_InitStructure);

	GPIO_SetBits(pinCodecCs.port, pinCodecCs.pin);
	GPIO_SetBits(pinCodecPdn.port, pinCodecPdn.pin); // codec pwd


	const uint16_t fff[3] = {0xa103, 0xa381, 0xa265};
	for(int i = 0; i<3; i++)
	{
		CODEC_Send(fff[i]);
	}
}

void CODEC_Send(uint16_t data)
{
	GPIO_ResetBits(pinCodecCs.port, pinCodecCs.pin);
	while(!SPI_I2S_GetFlagStatus(SPI2, SPI_I2S_FLAG_TXE));
	SPI_I2S_SendData(SPI2, data);

	while(!SPI_I2S_GetFlagStatus(SPI2, SPI_I2S_FLAG_TXE));
	while(SPI_I2S_GetFlagStatus(SPI2, SPI_I2S_FLAG_BSY));
	GPIO_SetBits(pinCodecCs.port, pinCodecCs.pin);

	HW_Delay(0xff);
}

void CODEC_Mute()
{
	CODEC_Send(0xa102);
}

void CODEC_Unmute()
{
	CODEC_Send(0xa103);
}
