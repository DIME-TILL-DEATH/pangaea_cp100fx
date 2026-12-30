#include "backend.h"
#if CP100FX_DSP3
#include "bulk_transfer.h"
#include "frame.h"

namespace DspControl {
static uint16_t checksum(uint8_t address, uint8_t parameter, const uint8_t* body, unsigned count)
{
    unsigned crc = wire_crc16_start(address, parameter);
    while (count--) crc = wire_crc16_octet(crc, *body++);
    return uint16_t(crc);
}

BulkStatus exchangeBulk(const BulkRequest& request)
{
    BulkStatus reply = {};
    if (request.module != WIRE_NAM && request.module != WIRE_IR) return reply;
    if (request.parameter != NAM_STATUS) {
        if (request.parameter < NAM_BEGIN || request.parameter > NAM_ACTIVATE) return reply;
        const unsigned n = wire_length(request.module, request.parameter);
        if (!n || n > sizeof request.body ||
            !DspFrame::write(request.module, request.parameter, request.body, n)) return reply;
    }
    uint8_t data[NAM_STATUS_BYTES];
    constexpr unsigned fields = NAM_STATUS_BYTES - NAM_CRC_BYTES;
    if (!DspFrame::read(request.module, NAM_STATUS, data, sizeof data) ||
        checksum(WIRE_READ | request.module, NAM_STATUS, data, fields) != DspFrame::readU16LE(data + fields))
        return reply;
    reply.id = DspFrame::readU16LE(data + NAM_ID_OFFSET);
    reply.next = DspFrame::readU16LE(data + NAM_NEXT_OFFSET);
    reply.crc = DspFrame::readU32LE(data + NAM_STATUS_CRC32_OFFSET);
    reply.state = data[NAM_STATE_OFFSET];
    reply.error = data[NAM_ERROR_OFFSET];
    reply.valid = true;
    return reply;
}


bool sealBulk(BulkRequest& request)
{
    if (request.module != WIRE_NAM && request.module != WIRE_IR) return false;
    if (request.parameter == NAM_STATUS) return true;
    if (request.parameter < NAM_BEGIN || request.parameter > NAM_ACTIVATE) return false;
    const unsigned n = wire_length(request.module, request.parameter);
    if (n < NAM_CRC_BYTES || n > sizeof request.body) return false;
    const unsigned fields = n - NAM_CRC_BYTES;
    DspFrame::writeU16LE(request.body + fields,
        checksum(request.module, request.parameter, request.body, fields));
    return true;
}
}
#endif
