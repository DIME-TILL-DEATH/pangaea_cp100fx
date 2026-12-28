#ifdef __MONO_MOD__
#include "frame.h"
#include "bus.h"

namespace DspFrame {
#if defined(__DEV_BOARD__) && defined(DSP_BOOT_DEBUG)
static const char* error;
const char* lastError() { return error; }
static void note(const char* message) { if (!error) error = message; }
#endif
static bool transfer(uint8_t address, uint8_t parameter, const uint8_t *tx, uint8_t *rx, unsigned size)
{
#if defined(__DEV_BOARD__) && defined(DSP_BOOT_DEBUG)
    error = nullptr;
#endif
    if (!size || size > WIRE_MAX_BODY || size != wire_length(address, parameter)) {
#if defined(__DEV_BOARD__) && defined(DSP_BOOT_DEBUG)
        note("SPI frame size");
#endif
        return false;
    }
    if (!DspBus::begin()) {
#if defined(__DEV_BOARD__) && defined(DSP_BOOT_DEBUG)
        note("SPI begin error");
#endif
        return false;
    }
    uint8_t received[WIRE_MAX_BODY], ignore;
    bool ok = DspBus::exchange(address, ignore) && DspBus::exchange(parameter, ignore);
#if defined(__DEV_BOARD__) && defined(DSP_BOOT_DEBUG)
    if (!ok) note("SPI header error");
#endif
    if (ok) {
        ok = DspBus::waitSignal(true);
#if defined(__DEV_BOARD__) && defined(DSP_BOOT_DEBUG)
        if (!ok) note("READY HIGH timeout");
#endif
    }
    // If the read bit is corrupted, padding must not be a valid gain.
    constexpr uint8_t readPadding = 0xff;
    for (unsigned i = 0; ok && i < size; ++i)
        ok = DspBus::exchange(tx ? tx[i] : readPadding, received[i]);
#if defined(__DEV_BOARD__) && defined(DSP_BOOT_DEBUG)
    if (!ok) note("SPI body error");
#endif
    const bool idle = DspBus::release();
#if defined(__DEV_BOARD__) && defined(DSP_BOOT_DEBUG)
    if (!idle) note("SPI release error");
#endif
    const bool rearmed = DspBus::waitSignal(false);
#if defined(__DEV_BOARD__) && defined(DSP_BOOT_DEBUG)
    if (!rearmed) note("READY LOW timeout");
#endif
    DspBus::end();
    if (!ok || !idle || !rearmed) return false;
    if (rx)
        for (unsigned i = 0; i < size; ++i) rx[i] = received[i];
    return true;
}

bool read(WireModule module, uint8_t parameter, uint8_t *data, unsigned size)
{
    return data && transfer(WIRE_READ | module, parameter, nullptr, data, size);
}

bool write(WireModule module, uint8_t parameter, const uint8_t *data, unsigned size)
{
    return data && transfer(module, parameter, data, nullptr, size);
}
}
#endif
