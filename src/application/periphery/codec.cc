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

	// AK4621 datasheet, "Control Register Setup Sequence":
	// 1) assert PDN low to reset the device and its registers;
	// 2) release PDN and wait for startup;
	// 3) program clock/format while ADC and DAC reset bits are zero;
	// 4) release ADC/DAC reset only after clock mode is configured.
	GPIO_ResetBits(pinCodecPdn.port, pinCodecPdn.pin);
	HW_Delay(0xffff);
	GPIO_SetBits(pinCodecPdn.port, pinCodecPdn.pin);
	HW_Delay(0xffffff);

	// AK4621 serial-control word: 10 | WRITE | register[4:0] | data[7:0].
	// 0x64: DIF=011 (I2S, retained from the previous 0x65 setting),
	// CMODE=0, CKS1:0=01 (512fs at normal speed), DFS1:0=00.
	// DEV_BOARD supplies MCLK/LRCK = 25 MHz / 48.828125 kHz = 512.
	CODEC_Send(0xa264);

	// RSTAD=1 and RSTDA=1: start ADC and DAC after clock/format setup.
	CODEC_Send(0xa103);

	// ADC SDTO is specified as zero for the first 516 LRCK cycles after
	// reset release. Wait beyond that initialization interval (~10.6 ms
	// at the DEV_BOARD sample rate) before the application starts testing RX.
	HW_Delay(0xffffff);

	// The old 0xA381 write asserted DAC soft mute. Leave register 03h at
	// reset default (SMUTE=0, DEM=off) so pass-through output is not muted.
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
