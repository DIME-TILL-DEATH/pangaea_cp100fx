#ifndef __DEV_BOARD__
#include "../periphery.h"

namespace Panel {
static volatile uint8_t key_reg_out[2];
static volatile uint16_t key_reg_in = 0xffff;
static volatile uint16_t completedWord;
static volatile bool pending;

void startShiftRegister()
{
    USART_InitTypeDef USART_InitStructure;
    USART_StructInit(&USART_InitStructure);
    NVIC_InitTypeDef NVIC_InitStructure = {};
    NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE;
    USART_ClockInitTypeDef USART_ClockStructure;
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_USART2, ENABLE);
    //================== Keys, fsw USART ====================================================
    USART_InitStructure.USART_Mode = USART_Mode_Tx|USART_Mode_Rx;
    USART_InitStructure.USART_BaudRate = 2000;
    USART_InitStructure.USART_WordLength = USART_WordLength_8b;
    USART_InitStructure.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
    USART_InitStructure.USART_Parity = USART_Parity_No;
    USART_InitStructure.USART_StopBits = USART_StopBits_1;
    USART_Init(USART2, &USART_InitStructure);
    USART_DMACmd(USART2, USART_DMAReq_Tx, ENABLE);
    USART_DMACmd(USART2, USART_DMAReq_Rx, ENABLE);

    USART_ClockStructInit(&USART_ClockStructure);

    USART_ClockStructure.USART_Clock = USART_Clock_Enable;
    USART_ClockStructure.USART_LastBit = USART_LastBit_Enable;
    USART_ClockStructure.USART_CPHA = USART_CPHA_2Edge;
    USART_ClockStructure.USART_CPOL = USART_CPOL_High;
    USART_ClockInit(USART2, &USART_ClockStructure);

    RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_DMA1, ENABLE);
    DMA_InitTypeDef DMA_InitStructure;
    DMA_StructInit(&DMA_InitStructure);

    DMA_Cmd(DMA1_Stream5, DISABLE);
    DMA_Cmd(DMA1_Stream6, DISABLE);
    DMA_DeInit (DMA1_Stream5);
    DMA_DeInit (DMA1_Stream6);

    DMA_InitStructure.DMA_Channel = DMA_Channel_4;
    DMA_InitStructure.DMA_PeripheralBaseAddr = (u32)&USART2->DR;
    DMA_InitStructure.DMA_Memory0BaseAddr = (u32)&key_reg_in;
    DMA_InitStructure.DMA_DIR = DMA_DIR_PeripheralToMemory;
    DMA_InitStructure.DMA_BufferSize = sizeof key_reg_in;
    DMA_InitStructure.DMA_PeripheralInc = DMA_PeripheralInc_Disable;
    DMA_InitStructure.DMA_MemoryInc = DMA_MemoryInc_Enable;
    DMA_InitStructure.DMA_PeripheralDataSize = DMA_PeripheralDataSize_Byte;
    DMA_InitStructure.DMA_MemoryDataSize = DMA_PeripheralDataSize_Byte;
    DMA_InitStructure.DMA_Mode = DMA_Mode_Circular;
    DMA_InitStructure.DMA_Priority = DMA_Priority_Medium;
    DMA_InitStructure.DMA_FIFOMode = DMA_FIFOMode_Disable;
    DMA_Init(DMA1_Stream5, &DMA_InitStructure);

    DMA_InitStructure.DMA_PeripheralBaseAddr = (u32)&USART2->DR;
    DMA_InitStructure.DMA_Memory0BaseAddr = (u32)&key_reg_out;
    DMA_InitStructure.DMA_DIR = DMA_DIR_MemoryToPeripheral;
    DMA_InitStructure.DMA_Mode = DMA_Mode_Normal;
    DMA_Init(DMA1_Stream6, &DMA_InitStructure);

    NVIC_InitStructure.NVIC_IRQChannel = DMA1_Stream5_IRQn;
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = NVIC_PRIORITY_KEYS_READ;
    NVIC_Init(&NVIC_InitStructure);

    GPIO_ResetBits(GPIOC, GPIO_Pin_4);
    USART_Cmd(USART2, ENABLE);
    DMA_Cmd(DMA1_Stream5, ENABLE);
    DMA_ITConfig(DMA1_Stream5, DMA_IT_TC, ENABLE);
    DMA1_Stream6->NDTR = sizeof key_reg_out;
    GPIO_SetBits(GPIOC, GPIO_Pin_4);
    DMA_Cmd(DMA1_Stream6, ENABLE);
}

bool takeShiftWord(uint16_t& word)
{
    taskENTER_CRITICAL();
    const bool fresh = pending;
    word = completedWord;
    pending = false;
    taskEXIT_CRITICAL();
    return fresh;
}

static void transferComplete()
{
    if (!DMA_GetITStatus(DMA1_Stream5, DMA_IT_TCIF5)) return;
    completedWord = key_reg_in;
    pending = true;
    GPIO_ResetBits(GPIOC, GPIO_Pin_4);
    DMA_ClearITPendingBit(DMA1_Stream5, DMA_IT_TCIF5);
    DMA_ClearITPendingBit(DMA1_Stream6, DMA_IT_TCIF6);
    DMA_Cmd(DMA1_Stream6, DISABLE);
    DMA1_Stream6->NDTR = sizeof key_reg_out;
    GPIO_SetBits(GPIOC, GPIO_Pin_4);
    DMA_Cmd(DMA1_Stream6, ENABLE);
}
}

extern "C" void DMA1_Stream5_IRQHandler()
{
    Panel::transferComplete();
}
#endif
