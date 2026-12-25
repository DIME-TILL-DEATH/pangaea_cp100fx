#ifdef __MONO_MOD__
#include "frame.h"
#include "bus.h"

namespace DspFrame {
static bool transfer(uint8_t address, uint8_t parameter, const uint8_t *tx, uint8_t *rx, unsigned size)
{
    if (!size || size > WIRE_MAX_BODY || size != wire_length(address, parameter)) return false;
    if (!DspBus::begin()) return false;
    uint8_t received[WIRE_MAX_BODY], ignore;
    bool ok = DspBus::exchange(address, ignore) &&
              DspBus::exchange(parameter, ignore) && DspBus::waitSignal(true);
    // If the read bit is corrupted, padding must not be a valid gain.
    constexpr uint8_t readPadding = 0xff;
    for (unsigned i = 0; ok && i < size; ++i)
        ok = DspBus::exchange(tx ? tx[i] : readPadding, received[i]);
    const bool idle = DspBus::release();
    const bool rearmed = DspBus::waitSignal(false);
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
