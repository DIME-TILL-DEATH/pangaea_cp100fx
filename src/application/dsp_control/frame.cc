#include "backend.h"
#if CP100FX_DSP3
#include "frame.h"
#include "bus.h"

namespace DspFrame {
#ifdef __DEV_BOARD__
static const char* error;
const char* lastError() { return error; }
static void note(const char* message) { if (!error) error = message; }
#endif
static bool transfer(uint8_t address, uint8_t parameter, const uint8_t *tx, uint8_t *rx, unsigned size)
{
#ifdef __DEV_BOARD__
    error = nullptr;
#endif
    if (!size || size > WIRE_MAX_BODY || (rx && size > WIRE_MAX_READ_BODY) ||
        size != wire_length(address, parameter)) {
#ifdef __DEV_BOARD__
        note("SPI frame size");
#endif
        return false;
    }
    if (!DspBus::begin()) {
#ifdef __DEV_BOARD__
        note("SPI begin error");
#endif
        return false;
    }
    // Only read responses need atomic publication. Do not put a bulk-sized
    // scratch array on the small TSharcTask stack or copy discarded MISO.
    uint8_t received[WIRE_MAX_READ_BODY], ignore;
    bool ok = DspBus::exchange(address, ignore) && DspBus::exchange(parameter, ignore);
#ifdef __DEV_BOARD__
    if (!ok) note("SPI header error");
#endif
    if (ok) {
        ok = DspBus::waitSignal(true);
#ifdef __DEV_BOARD__
        if (!ok) note("READY HIGH timeout");
#endif
    }
    // If the read bit is corrupted, padding must not be a valid gain.
    constexpr uint8_t readPadding = 0xff;
    for (unsigned i = 0; ok && i < size; ++i)
        ok = DspBus::exchange(tx ? tx[i] : readPadding, rx ? received[i] : ignore);
#ifdef __DEV_BOARD__
    if (!ok) note("SPI body error");
#endif
    const bool idle = DspBus::release();
#ifdef __DEV_BOARD__
    if (!idle) note("SPI release error");
#endif
    const bool rearmed = DspBus::waitSignal(false);
#ifdef __DEV_BOARD__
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
