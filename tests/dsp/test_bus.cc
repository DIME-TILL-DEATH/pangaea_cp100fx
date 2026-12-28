#include "appdefs.h"
#include "bus.h"
#include "frame.h"
#include <cstring>
#include "telemetry.h"
#include "led.h"
#include <initializer_list>
#include <cassert>
#include <cstdio>

constexpr uint16_t codec = 0xcb5f;
Spi regs{codec, SPI_SR_TXE | SPI_SR_RXNE, 0};
Spi *SPI2 = &regs;
TickType_t tick = UINT32_MAX-3;
GPIO_TypeDef ports[3];
bool readyHigh, selected, pending, driving;

int main()
{
    assert(DspBus::init());
    LED_SetState(LED_FX_RED, DISABLED);
    assert(!selected);
    readyHigh = true;
    assert(!DspBus::begin() && regs.CR1==codec && !selected);
    readyHigh = false;
    assert(DspBus::begin() && selected && regs.CR1==0x35f);
    LED_SetState(LED_FX_RED, ENABLED);
    assert(selected);
    uint8_t rx;
    assert(DspBus::exchange(37,rx) && rx==37);
    readyHigh = true;
    pending = true;
    DspBus::readyIrq();
    assert(!pending && DspBus::waitSignal(true));
    assert(DspBus::release() && !selected && !driving);
    // Stale edge does not satisfy return-to-idle.
    assert(!DspBus::waitSignal(false));
    readyHigh = false;
    assert(DspBus::waitSignal(false));
    DspBus::end();
    assert(regs.CR1==codec && DspBus::audioReady()); // grant was in-frame
    readyHigh = pending = true;
    DspBus::readyIrq();
    readyHigh = false; // task missed the entire high pulse
    assert(!DspBus::audioReady() && !(regs.CR1 & SPI_CR1_SPE));
    assert(DspBus::audioReady() && regs.CR1==codec);
    // No DSP grant, stuck RXNE, overrun and busy before select.
    for (unsigned status : {3u,2u,66u,130u}) {
        regs.SR=status;
        assert(!DspControl::probe());
#if defined(__DEV_BOARD__) && defined(DSP_BOOT_DEBUG)
        const char* expected = status == 3u ? "READY HIGH timeout" :
            status == 2u ? "SPI header error" : "SPI begin error";
        assert(std::strcmp(DspFrame::lastError(), expected) == 0);
#endif
        assert(regs.CR1==codec && !selected);
    }
    puts("SPI2 mode, timeout and CS recovery PASS");
}
