#include "dsp_pins.h"
#include <vector>
#include <cstdio>
#include <string>

GPIO_TypeDef ports[3];
static std::vector<uint8_t> bytes;
static unsigned limit, resets;
static bool enabled, nss;

struct BootSpi {
    struct Data {
        void operator=(uint8_t b) {
            assert(enabled && nss && (resets || bytes.empty()));
            bytes.push_back(b);
        }
    } DR;
    struct Status {
        operator uint16_t() const { return bytes.size() < limit ? SPI_SR_TXE : SPI_SR_BSY; }
    } SR;
} boot;

enum { SPI_NSSInternalSoft_Reset, DISABLE = 0 };
void SPI_NSSInternalSoftwareConfig(BootSpi *, int value) { nss = value == SPI_NSSInternalSoft_Reset; }
void SPI_Cmd(BootSpi *, int value) { enabled = value == ENABLE; }
void releaseReset(GPIO_TypeDef *port, int pin)
{
#ifdef __DEV_BOARD__
    assert(port == GPIOC && pin == GPIO_Pin_0);
#else
    assert(port == GPIOA && pin == GPIO_Pin_0);
#endif
    assert(bytes.size() == 1 && bytes.front() == 0);
    ++resets;
}
#define SPI2 (&boot)
#define GPIO_SetBits releaseReset
#include "dsp_boot.h"

int main()
{
    const uint8_t image[] = {0xa5, 0x80, 0x01, 0x37, 0x42};
    for (limit = 1; limit <= 10; ++limit) {
        bytes.clear();
        resets = 0;
        nss = false;
        unsigned queued = 99;
        const char* error = DspBoot::load(image, image + sizeof image, &queued);
        assert(!enabled && resets == 1);
        assert(queued == (limit <= 4 ? 0u : (limit < 9 ? limit - 4 : 5u)));
        assert((error == nullptr) == (limit == 10));
        if (limit < 4) assert(std::string(error) == "LDR prefix timeout");
        else if (limit < 9) assert(std::string(error) == "LDR data timeout");
        else if (limit == 9) assert(std::string(error) == "LDR final timeout");
        assert(bytes.size() == (limit < 9 ? limit : 9));
        for (unsigned i = 0; i < bytes.size(); ++i)
            assert(bytes[i] == (i < 4 ? 0 : image[i - 4]));
    }
    puts("Boot prefix, byte order, reset and stalled SPI PASS");
}
