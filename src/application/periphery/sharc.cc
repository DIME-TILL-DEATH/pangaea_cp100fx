#include "sharc.h"

#include "gpio.h"
#include "eeprom.h"
#include "periphery.h"
#include "serial.h"

#include "system.h"
#include "preset.h"
#include "modules.h"

#include "bitmaps.h"

#include "dsp_pins.h"
#ifdef __MONO_MOD__
#include "dsp_boot.h"

// Hold reset through storage/UI setup. Never called by the reconnect path.
void SHARC_HoldReset()
{
    RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOA | RCC_AHB1Periph_GPIOB |
                           RCC_AHB1Periph_GPIOC, ENABLE);
    GPIO_ResetBits(pinAdspReset.port, pinAdspReset.pin);
    GPIO_InitTypeDef gpio = {};
    gpio.GPIO_Pin = pinAdspReset.pin;
    gpio.GPIO_Mode = GPIO_Mode_OUT;
    gpio.GPIO_OType = GPIO_OType_PP;
    gpio.GPIO_Speed = GPIO_High_Speed;
    gpio.GPIO_PuPd = GPIO_PuPd_UP;
    GPIO_Init(pinAdspReset.port, &gpio);
    dspSelectOutput(false);
    GPIO_SetBits(pinAdspCs.port, pinAdspCs.pin);
}
#endif

void SHARC_SpiInit(TSharcSpiMode mode)
{
	RCC_APB1PeriphClockCmd(RCC_APB1Periph_SPI2, ENABLE);

	SPI_Cmd(SPI2, DISABLE);
	SPI_InitTypeDef SPI_InitStructure;
	SPI_StructInit(&SPI_InitStructure);
	SPI_I2S_DeInit (SPI2);
#ifdef __MONO_MOD__
	// DAI_P07 is high or undriven until audio DMA is running.
	RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOC | RCC_AHB1Periph_GPIOB, ENABLE);
	GPIO_InitTypeDef ready;
	GPIO_StructInit(&ready);
	ready.GPIO_Pin = pinAdspRdy.pin;
	ready.GPIO_Mode = GPIO_Mode_IN;
	ready.GPIO_PuPd = GPIO_PuPd_UP;
	GPIO_Init(pinAdspRdy.port, &ready);

	// After boot, the paired DSP driver restores AK4621 mode after every frame.
	// SCK/MOSI are PB13/PC3 (AF5); MISO is not used. APB1 is 42 MHz,
	// so /16 keeps CCLK at 2.625 MHz, below AK4621's 5 MHz maximum.
	SPI_InitStructure.SPI_Direction = (mode == TSharcSpiMode::SPI_MASTER)
		? SPI_Direction_1Line_Tx : SPI_Direction_2Lines_FullDuplex;
#else
	SPI_InitStructure.SPI_Direction = SPI_Direction_2Lines_FullDuplex;
#endif
	if(mode == TSharcSpiMode::SPI_SLAVE)
	{
		SPI_InitStructure.SPI_DataSize = SPI_DataSize_8b;
		SPI_InitStructure.SPI_Mode = SPI_Mode_Slave;
		SPI_InitStructure.SPI_FirstBit = SPI_FirstBit_LSB;
		SPI_InitStructure.SPI_NSS = SPI_NSS_Soft;
	}
	else
	{
		SPI_InitStructure.SPI_DataSize = SPI_DataSize_16b;
		SPI_InitStructure.SPI_Mode = SPI_Mode_Master;
		SPI_InitStructure.SPI_FirstBit = SPI_FirstBit_MSB;
		SPI_InitStructure.SPI_NSS = SPI_NSS_Soft;
	}
#ifdef __MONO_MOD__
	SPI_InitStructure.SPI_BaudRatePrescaler = SPI_BaudRatePrescaler_16;
#else
	SPI_InitStructure.SPI_BaudRatePrescaler = SPI_BaudRatePrescaler_2;
#endif
	SPI_InitStructure.SPI_CPHA = SPI_CPHA_2Edge;
	SPI_InitStructure.SPI_CPOL = SPI_CPOL_High;
	SPI_InitStructure.SPI_CRCPolynomial = 7;

	SPI_Init(SPI2, &SPI_InitStructure);
#ifndef __MONO_MOD__
	SPI_Cmd(SPI2, ENABLE);
	HW_Delay(0xffffff); // 0x1ffffff start, 0x3ffffff end
#endif
}

void SHARC_StartupLoad()
{
#ifdef __MONO_MOD__
    extern uint8_t _binary_Pangaea_CP100FX_NAM_ldr_start[];
    extern uint8_t _binary_Pangaea_CP100FX_NAM_ldr_end[];
    DspBoot::load(_binary_Pangaea_CP100FX_NAM_ldr_start,
                  _binary_Pangaea_CP100FX_NAM_ldr_end);
#else
	RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOA|RCC_AHB1Periph_GPIOB|RCC_AHB1Periph_GPIOC, ENABLE);
	RCC_APB2PeriphClockCmd(RCC_APB2Periph_SYSCFG, ENABLE);

	GPIO_InitTypeDef GPIO_InitStructure;

	GPIO_InitStructure.GPIO_Pin = pinAdspRdy.pin;           // DSP feedback
	GPIO_InitStructure.GPIO_Speed = GPIO_High_Speed;
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IN;
	GPIO_InitStructure.GPIO_OType = GPIO_OType_PP;
	GPIO_InitStructure.GPIO_PuPd = GPIO_PuPd_UP;
	GPIO_Init(pinAdspRdy.port, &GPIO_InitStructure);

	SYSCFG_EXTILineConfig(extiAdspRdy.portSource, extiAdspRdy.pinSource);

	EXTI_InitTypeDef EXTI_InitStruct;
	EXTI_InitStruct.EXTI_Mode = EXTI_Mode_Interrupt;
	EXTI_InitStruct.EXTI_Trigger = EXTI_Trigger_Falling;
	EXTI_InitStruct.EXTI_LineCmd = ENABLE;
	EXTI_InitStruct.EXTI_Line = extiAdspRdy.line;// wait sharc?
	EXTI_Init(&EXTI_InitStruct);


	GPIO_InitStructure.GPIO_Pin = pinAdspReset.pin;
	GPIO_InitStructure.GPIO_Mode = GPIO_Mode_OUT;
	GPIO_Init(pinAdspReset.port, &GPIO_InitStructure);
	GPIO_ResetBits(pinAdspReset.port, pinAdspReset.pin);

	GPIO_InitStructure.GPIO_Pin = pinAdspCs.pin; //  dsp_cs
	GPIO_Init(pinAdspCs.port, &GPIO_InitStructure);
	GPIO_SetBits(pinAdspCs.port, pinAdspCs.pin);

	SPI_NSSInternalSoftwareConfig(SPI2, SPI_NSSInternalSoft_Reset);
	SHARC_SendData(0);
	GPIO_SetBits(pinAdspReset.port, pinAdspReset.pin);	//reset pin

	for(size_t i = 0; i<3; i++)
		SHARC_SendData(0);

	extern uint8_t _binary_Pangaea_CP100FX_stereo_ldr_start;
	extern uint8_t _binary_Pangaea_CP100FX_stereo_ldr_end;
	uint8_t *binaryStart = &_binary_Pangaea_CP100FX_stereo_ldr_start;
	size_t binarySize = (size_t)(&_binary_Pangaea_CP100FX_stereo_ldr_end - binaryStart);
	for(size_t i = 0; i < binarySize; i++)
		SHARC_SendData(binaryStart[i]);
#endif
}

void SHARC_WaitForReady()
{
	while(EXTI_GetITStatus(extiAdspRdy.line) == RESET);
	EXTI_ClearITPendingBit(extiAdspRdy.line);
}

void SHARC_SendData(uint16_t data)
{
	while(!SPI_I2S_GetFlagStatus(SPI2, SPI_I2S_FLAG_TXE));
	SPI_I2S_SendData(SPI2, data);
}

void SHARC_LoadAllData()
{
	uint32_t buf;
	uint8_t loadProgress = 0;

	GPIO_ResetBits(pinAdspCs.port, pinAdspCs.pin);
	for(uint8_t i = 0; i<99; i++)
	{
		if(EEPROM_LoadPreset(i, &currentPreset))
		{
			SHARC_WaitForReady();
			SHARC_SendData(i);
			SHARC_SendData(i);

			for(uint32_t ii = 0; ii<4096; ii++)	//CAB_DATA_SIZE / 3
			{
				buf = currentPreset.cab1Data[ii*3]<<8;
				buf |= currentPreset.cab1Data[ii*3+1]<<16;
				buf |= currentPreset.cab1Data[ii*3+2]<<24;

				SHARC_WaitForReady();
				SHARC_SendData(buf>>16);
				SHARC_SendData(buf);
			}

			for(uint32_t ii = 0; ii<4096; ii++) //CAB_DATA_SIZE / 3
			{
#ifdef __MONO_MOD__
				if(System::cab_type == CAB_CONFIG_STEREO)
				{
					buf = currentPreset.cab2Data[ii*3]<<8;
					buf |= currentPreset.cab2Data[ii*3+1]<<16;
					buf |= currentPreset.cab2Data[ii*3+2]<<24;
				}
				else
				{
					buf = currentPreset.cabAuxData[ii*3]<<8;
					buf |= currentPreset.cabAuxData[ii*3+1]<<16;
					buf |= currentPreset.cabAuxData[ii*3+2]<<24;
				}
#endif

#ifdef __STEREO_MOD__
				buf = currentPreset.cab2Data[ii*3]<<8;
				buf |= currentPreset.cab2Data[ii*3+1]<<16;
				buf |= currentPreset.cab2Data[ii*3+2]<<24;
#endif

				SHARC_WaitForReady();
				SHARC_SendData(buf>>16);
				SHARC_SendData(buf);
			}

			for(uint32_t ii = 0; ii<512; ii++) //sizeof(Preset::TModulesData)
			{
				buf = currentPreset.modulesBuf[ii];

				SHARC_WaitForReady();
				SHARC_SendData(buf>>16);
				SHARC_SendData(buf);
			}
		}

		loadProgress++;
		progress_bar((168/2-50), 3, loadProgress);
	}

	SHARC_WaitForReady();
	SHARC_SendData(100);
	SHARC_SendData(100);

	while(!SPI_I2S_GetFlagStatus(SPI2, SPI_I2S_FLAG_TXE));
	while(SPI_I2S_GetFlagStatus(SPI2, SPI_I2S_FLAG_BSY));
	GPIO_SetBits(pinAdspCs.port, pinAdspCs.pin);
}

void DSP_SendParameter(dsp_module_address_t module_address, uint8_t parameter_address, uint8_t value)
{
	SHARC_WaitForReady();

	GPIO_ResetBits(pinAdspCs.port, pinAdspCs.pin);

	SHARC_SendData(parameter_address | value << 8);
	SHARC_SendData(module_address);

	while(!SPI_I2S_GetFlagStatus(SPI2, SPI_I2S_FLAG_TXE));

	while(SPI_I2S_GetFlagStatus(SPI2, SPI_I2S_FLAG_BSY));
	GPIO_SetBits(pinAdspCs.port, pinAdspCs.pin);
}

void DSP_SendPrimaryData(uint8_t* cabMainData, uint8_t* cabAuxData, Preset::TModulesData* modulesData, uint8_t presetNum) // (0, presetNum, 0
{
	if(!modulesData) return;
	SHARC_WaitForReady();

	GPIO_ResetBits(pinAdspCs.port, pinAdspCs.pin);

	SHARC_SendData(presetNum);
	SHARC_SendData(DSP_ADDRESS_CAB_DATA_PRIMARY);

	uint32_t sendBuf;
	for(uint32_t i = 0; i < 4096; i++)
	{
		if(!cabMainData)
		{
			sendBuf = (i==0) ? 0x7fffff00 : 0x00000000;
		}
		else
		{
			sendBuf = cabMainData[i * 3] << 8;
			sendBuf |= cabMainData[i * 3 + 1] << 16;
			sendBuf |= cabMainData[i * 3 + 2] << 24;
		}

		SHARC_WaitForReady();
		SHARC_SendData(sendBuf >> 16);
		SHARC_SendData(sendBuf);
	}

#ifdef __MONO_MOD__
	if(System::cab_type != CAB_CONFIG_STEREO)
	{
		for(uint32_t i = 0; i < 4096; i++)
		{
			if(!cabAuxData)
			{
				sendBuf = (i==0) ? 0x7fffff00 : 0x00000000;
			}
			else
			{
				sendBuf = cabAuxData[i * 3] << 8;
				sendBuf |= cabAuxData[i * 3 + 1] << 16;
				sendBuf |= cabAuxData[i * 3 + 2] << 24;
			}

			SHARC_WaitForReady();
			SHARC_SendData(sendBuf >> 16);
			SHARC_SendData(sendBuf);
		}
	}
#endif

	while(!SPI_I2S_GetFlagStatus(SPI2, SPI_I2S_FLAG_TXE));

	uint8_t* modulesDataBuf_ptr = (uint8_t*)modulesData;

	for(uint32_t i = 0; i < 512; i++)
	{
		SHARC_WaitForReady();
		SHARC_SendData(0);
		SHARC_SendData(modulesDataBuf_ptr[i]);
	}

	while(!SPI_I2S_GetFlagStatus(SPI2, SPI_I2S_FLAG_TXE));
	while(SPI_I2S_GetFlagStatus(SPI2, SPI_I2S_FLAG_BSY));
	GPIO_SetBits(pinAdspCs.port, pinAdspCs.pin);
}

void DSP_SendCab2Data(uint8_t* data, uint8_t presetNum)
{
	if(!data) return;

	SHARC_WaitForReady();

	GPIO_ResetBits(pinAdspCs.port, pinAdspCs.pin);

	SHARC_SendData(presetNum);
	SHARC_SendData(DSP_ADDRESS_CAB_DATA_SECONDARY);

	uint32_t send_buf;
	for(int i = 0; i < 4096; i++)
	{
		if(!data)
		{
			send_buf = (i==0) ? 0x7fffff00 : 0x00000000;
		}
		else
		{
			send_buf = data[i * 3] << 8;
			send_buf |= data[i * 3 + 1] << 16;
			send_buf |= data[i * 3 + 2] << 24;
		}

		SHARC_WaitForReady();
		SHARC_SendData(send_buf >> 16);
		SHARC_SendData(send_buf);
	}

	while(!SPI_I2S_GetFlagStatus(SPI2, SPI_I2S_FLAG_TXE));
	while(SPI_I2S_GetFlagStatus(SPI2, SPI_I2S_FLAG_BSY));
	GPIO_SetBits(pinAdspCs.port, pinAdspCs.pin);
}
