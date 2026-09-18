#ifndef GPIO_H_
#define GPIO_H_

#include "appdefs.h"

void HW_GpioInit();
void HW_AdcPinInit();
void HW_PinUsbInit();

void HW_PinUsbDrop();

void HW_ExtiInit();

void HW_PortBConf(uint8_t mode);

typedef struct
{
    GPIO_TypeDef* port;
    uint16_t pin;
}TControlPin;

typedef struct
{
    uint8_t portSource;
    uint8_t pinSource;
    uint32_t line;
}TExtiLine;

extern TControlPin pinEncA;
extern TControlPin pinEncB;
extern TControlPin pinEncButton;

extern TExtiLine extiEncA;
extern TExtiLine extiEncB;
extern TExtiLine extiEncButton;

extern TControlPin pinSdDetect;

extern TControlPin pinSerTx;
extern TControlPin pinSerCk;

#endif /* GPIO_H_ */
