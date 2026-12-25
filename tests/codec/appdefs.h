#pragma once
#include <stdint.h>

// Minimal host doubles for the GPIO, SPI2 and RTOS calls in codec.cc.
using TickType_t = uint32_t;
#define pdMS_TO_TICKS(ms) (ms)
extern TickType_t ticks;
inline TickType_t xTaskGetTickCount() { return ticks; }
struct GPIO_TypeDef {};
struct GPIO_InitTypeDef {
	unsigned GPIO_Pin, GPIO_Mode, GPIO_Speed, GPIO_OType, GPIO_PuPd;
};
extern GPIO_TypeDef port;
#define GPIOB (&port)
#define GPIOC (&port)
#define GPIOA (&port)
enum { GPIO_Pin_7=7, GPIO_Pin_8, GPIO_Pin_9, GPIO_Pin_10,
	GPIO_High_Speed, GPIO_Mode_OUT, GPIO_OType_PP, GPIO_PuPd_UP,
	RCC_AHB1Periph_GPIOA, RCC_AHB1Periph_GPIOB, RCC_AHB1Periph_GPIOC,
	RCC_APB2Periph_SYSCFG, ENABLE, SPI2, SPI_I2S_FLAG_TXE, SPI_I2S_FLAG_BSY };
inline void RCC_AHB1PeriphClockCmd(int,int) {}
inline void RCC_APB2PeriphClockCmd(int,int) {}
inline void GPIO_Init(GPIO_TypeDef*,GPIO_InitTypeDef*) {}
void GPIO_SetBits(GPIO_TypeDef*,uint16_t);
void GPIO_ResetBits(GPIO_TypeDef*,uint16_t);
inline bool SPI_I2S_GetFlagStatus(int,int flag) { return flag == SPI_I2S_FLAG_TXE; }
void SPI_I2S_SendData(int,uint16_t);
