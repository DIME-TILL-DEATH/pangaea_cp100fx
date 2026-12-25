#ifdef __DEV_BOARD__
#include "master.h"
#include "bus.h"

namespace DspMaster {
static bool transfer(uint8_t address, uint8_t param, uint8_t *data, unsigned n)
{
    if (!n || n > WIRE_MAX_BODY || n != wire_length(address, param)) return false;
    if (!DspBus::begin()) return false;
    uint8_t received[WIRE_MAX_BODY], ignore;
    const bool reading = (address & WIRE_READ) != 0;
    bool ok = DspBus::exchange(address, ignore) &&
              DspBus::exchange(param, ignore) && DspBus::waitSignal(true);
    // If the read bit is corrupted, 0xff cannot be a valid gain write.
    for (unsigned i = 0; ok && i < n; ++i)
        ok = DspBus::exchange(reading ? 0xff : data[i], received[i]);
    const bool idle = DspBus::release();
    const bool rearmed = DspBus::waitSignal(false);
    DspBus::end();
    if (!ok || !idle || !rearmed) return false;
    if (reading)
        for (unsigned i = 0; i < n; ++i) data[i] = received[i];
    return true;
}

static uint16_t le16(const uint8_t *p)
{
    return uint16_t(p[0]) | (uint16_t(p[1]) << 8);
}

static uint32_t le32(const uint8_t *p)
{
    return le16(p) | (uint32_t(le16(p+2)) << 16);
}

static bool readWord(uint8_t param, uint32_t& result)
{
    uint8_t data[4];
    if (!transfer(WIRE_READ | WIRE_SYSTEM, param, data, sizeof data)) return false;
    result = le32(data);
    return true;
}

bool probe()
{
    uint32_t id;
    return readWord(WIRE_INFO, id) && id == WIRE_INFO_VALUE;
}

bool readBudget(uint32_t& cycles) { return readWord(WIRE_BUDGET, cycles); }

bool readVolume(uint8_t& master, uint8_t& expression)
{
    uint8_t pair[2];
    if (!transfer(WIRE_READ | WIRE_MASTER, WIRE_PARAMS, pair, 2) ||
        pair[0] > 127 || pair[1] > 127) return false;
    master = pair[0];
    expression = pair[1];
    return true;
}

bool setVolume(uint8_t master, uint8_t expression)
{
    uint8_t pair[] = {master, expression};
    return master <= 127 && expression <= 127 &&
        transfer(WIRE_MASTER, WIRE_PARAMS, pair, 2);
}

bool setControl(uint8_t param, uint8_t value)
{
    return value <= 127 && transfer(WIRE_MASTER, param, &value, 1);
}

static bool readFields(uint8_t param, uint32_t (&fields)[8])
{
    uint8_t data[32];
    if (!transfer(WIRE_READ | WIRE_SYSTEM, param, data, sizeof data)) return false;
    for (unsigned i = 0; i < 8; ++i) fields[i] = le32(data + 4*i);
    return true;
}

bool readLoad(Performance& data)
{
    uint32_t v[8];
    if (!readFields(WIRE_LOAD, v)) return false;
    data = {v[0],v[1],v[2],v[3],v[4],v[5],v[6],v[7]};
    return true;
}

bool readFaults(uint32_t (&fields)[8]) { return readFields(WIRE_FAULTS, fields); }

bool readLevels(uint8_t tap, Levels& data)
{
    uint8_t p[8];
    if (tap >= TAP_COUNT ||
        !transfer(WIRE_READ | WIRE_SYSTEM, WIRE_METER_BASE + tap, p, sizeof p) ||
        p[0] != tap || (p[1] & ~(TAP_VALID | TAP_CLIP_L | TAP_CLIP_R))) return false;
    data = {p[0],p[1],le16(p+2),le16(p+4),le16(p+6)};
    return true;
}
}
#endif
