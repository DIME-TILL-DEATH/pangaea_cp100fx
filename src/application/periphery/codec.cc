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

#ifdef __DEV_BOARD__
	// Preload output latches so enabling the pins cannot pulse CS or release PDN.
	GPIO_SetBits(pinCodecCs.port, pinCodecCs.pin);
	GPIO_ResetBits(pinCodecPdn.port, pinCodecPdn.pin);
#endif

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
#ifndef __DEV_BOARD__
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
#endif
}

#ifdef __DEV_BOARD__
static
#endif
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

#ifdef __DEV_BOARD__
// Only TSharcTask writes SPI2. Preserve tuner/USB requests across DSP reloads.
static volatile bool muteRequested;

bool CODEC_Service(bool ready)
{
	const TickType_t now = xTaskGetTickCount();
	enum Phase { Waiting, Qualifying, Powering, Starting, Running };
	static Phase phase = Waiting;
	static TickType_t since;
	static bool muted;

	if(!ready)
	{
		if(phase != Waiting)
			GPIO_ResetBits(pinCodecPdn.port, pinCodecPdn.pin);
		phase = Waiting;
		return false;
	}

	const TickType_t elapsed = now - since; // unsigned tick wrap is intentional
	switch(phase)
	{
	case Waiting:
		since = now;
		phase = Qualifying;
		break;
	case Qualifying:
		if(elapsed < pdMS_TO_TICKS(5) + 1) break;
		GPIO_SetBits(pinCodecPdn.port, pinCodecPdn.pin);
		since = xTaskGetTickCount();
		phase = Powering;
		break;
	case Powering:
		if(elapsed < pdMS_TO_TICKS(100) + 1) break;
		CODEC_Send(0xa264); // I2S, 512fs, still in reset
		muted = muteRequested;
		CODEC_Send(muted ? 0xa102 : 0xa103);
		since = xTaskGetTickCount();
		phase = Starting;
		break;
	case Starting:
		if(elapsed < pdMS_TO_TICKS(15) + 1) break; // >516 LRCK
		CODEC_Send(0xa301); // formerly written by UI at startup
		phase = Running;
		break;
	case Running:
		if(muted != muteRequested)
		{
			muted = muteRequested;
			CODEC_Send(muted ? 0xa102 : 0xa103);
		}
		break;
	}
	return phase == Running;
}

void CODEC_Mute() { muteRequested = true; }
void CODEC_Unmute() { muteRequested = false; }
#else
void CODEC_Mute()
{
	CODEC_Send(0xa102);
}

void CODEC_Unmute()
{
	CODEC_Send(0xa103);
}
#endif
