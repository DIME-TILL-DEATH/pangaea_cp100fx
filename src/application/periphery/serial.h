#ifndef SERIAL_H_
#define SERIAL_H_

#include "appdefs.h"

void HW_SpiInit(uint8_t type);
void HW_I2sInit();
void HW_UartInit();

#ifndef __DEV_BOARD__
void HW_ReadKeysEnable();

uint16_t HW_KeyInValue();
#endif

#endif /* SERIAL_H_ */
