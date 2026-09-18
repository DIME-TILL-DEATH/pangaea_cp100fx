#ifndef _LCD_H_
#define _LCD_H_

#include "appdefs.h"
#include "gpio.h"

#define LCD_SCREEN_WIDTH 128
#define LCD_HEIGHT_WIDTH 128

//#define CS GPIO_Pin_1
//#define RS GPIO_Pin_0

extern TControlPin pinOledDC;
extern TControlPin pinOledCS;
extern TControlPin pinOledReset;

void LCD_Init(void);
void LCD_Clear(void);
void LCD_WriteData(uint32_t data, uint16_t count = 1);
void LCD_WriteData(const uint8_t* data_ptr, uint16_t dataSize);
void LCD_WriteInstruction(uint32_t instr);

void LCD_SetPageAddress(unsigned char add);
void LCD_SetColumnAddress(unsigned char add);

#endif /* _LCD_H_ */
