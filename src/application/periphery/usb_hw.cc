#include "usb_hw.h"
#include "../usb/tinyusb_sdk.h"

namespace UsbHardware {

void init()
{
    RCC_AHB1PeriphClockCmd(RCC_AHB1Periph_GPIOA, ENABLE);
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_SYSCFG, ENABLE);
    RCC_AHB2PeriphClockCmd(RCC_AHB2Periph_OTG_FS, ENABLE);
    // Complete the clock enable before touching the peripheral/reset.
    (void)RCC->AHB2ENR;
    RCC_AHB2PeriphResetCmd(RCC_AHB2Periph_OTG_FS, ENABLE);
    RCC_AHB2PeriphResetCmd(RCC_AHB2Periph_OTG_FS, DISABLE);
    (void)RCC->AHB2RSTR;
    __DSB();

    GPIO_InitTypeDef gpio;
    GPIO_StructInit(&gpio);
    gpio.GPIO_Pin = GPIO_Pin_11 | GPIO_Pin_12;
    gpio.GPIO_Mode = GPIO_Mode_AF;
    gpio.GPIO_Speed = GPIO_Speed_100MHz;
    gpio.GPIO_OType = GPIO_OType_PP;
    gpio.GPIO_PuPd = GPIO_PuPd_NOPULL;
    GPIO_Init(GPIOA, &gpio);
    GPIO_PinAFConfig(GPIOA, GPIO_PinSource11, GPIO_AF_OTG_FS);
    GPIO_PinAFConfig(GPIOA, GPIO_PinSource12, GPIO_AF_OTG_FS);

    // Keep PA9 as the existing VBUS input. Never drive the host's VBUS.
    NVIC_DisableIRQ(OTG_FS_IRQn);
    NVIC_ClearPendingIRQ(OTG_FS_IRQn);
    NVIC_SetPriority(OTG_FS_IRQn, configLIBRARY_MAX_SYSCALL_INTERRUPT_PRIORITY + 1);
    // TinyUSB enables the IRQ only after its RTOS queue is ready.
}

void deinit()
{
    NVIC_DisableIRQ(OTG_FS_IRQn);
    RCC_AHB2PeriphResetCmd(RCC_AHB2Periph_OTG_FS, ENABLE);
    RCC_AHB2PeriphResetCmd(RCC_AHB2Periph_OTG_FS, DISABLE);
    NVIC_ClearPendingIRQ(OTG_FS_IRQn);
    RCC_AHB2PeriphClockCmd(RCC_AHB2Periph_OTG_FS, DISABLE);
}

bool vbus() { return (GPIOA->IDR & GPIO_Pin_9) != 0; }

}

extern "C" void OTG_FS_IRQHandler()
{
    tud_int_handler(0);
}

extern "C" uint32_t tusb_time_millis_api()
{
    return uint32_t(cortex_isr_num() ? xTaskGetTickCountFromISR() : xTaskGetTickCount())
           * portTICK_PERIOD_MS;
}

extern "C" void usb_serial_number(char out[25])
{
    // RM0090: 96-bit unique device ID. Stable across USB profiles.
    const volatile uint32_t* uid = reinterpret_cast<const volatile uint32_t*>(0x1FFF7A10u);
    static const char hex[] = "0123456789ABCDEF";
    for (unsigned word = 0; word < 3; ++word) {
        const uint32_t v = uid[word];
        for (unsigned n = 0; n < 8; ++n)
            out[word * 8 + n] = hex[(v >> (28 - n * 4)) & 15u];
    }
    out[24] = 0;
}
