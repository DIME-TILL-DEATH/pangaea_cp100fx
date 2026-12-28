#ifdef __MONO_MOD__
#include "nam_transfer.h"
#include "frame.h"
#include "../nam/crc32.h"

namespace Nam {
static uint16_t checksum(uint8_t address, uint8_t parameter, const uint8_t* body, unsigned count)
{
    unsigned crc = wire_crc16_start(address, parameter);
    while (count--) crc = wire_crc16_octet(crc, *body++);
    return uint16_t(crc);
}

Status exchange(const Request& request)
{
    Status reply = {};
    if (request.parameter != NAM_STATUS) {
        const unsigned n = wire_length(WIRE_NAM, request.parameter);
        if (!n || n > sizeof request.body ||
            !DspFrame::write(WIRE_NAM, request.parameter, request.body, n)) return reply;
    }
    uint8_t data[NAM_STATUS_BYTES];
    constexpr unsigned fields = NAM_STATUS_BYTES - NAM_CRC_BYTES;
    if (!DspFrame::read(WIRE_NAM, NAM_STATUS, data, sizeof data) ||
        checksum(WIRE_READ | WIRE_NAM, NAM_STATUS, data, fields) != DspFrame::readU16LE(data + fields))
        return reply;
    reply.id = DspFrame::readU16LE(data + NAM_ID_OFFSET);
    reply.next = DspFrame::readU16LE(data + NAM_NEXT_OFFSET);
    reply.crc = DspFrame::readU32LE(data + NAM_STATUS_CRC32_OFFSET);
    reply.state = data[NAM_STATE_OFFSET];
    reply.error = data[NAM_ERROR_OFFSET];
    reply.valid = true;
    return reply;
}

Result BinarySource::prepare(uint32_t& crc)
{
    constexpr uint32_t magic = 0x3150324eu; // N2P1
    constexpr unsigned headerSize = 28, versionOffset = 4, payloadSizeOffset = 20, crcOffset = 24;
    if (size() != NAM_IMAGE_BYTES) return Result::Invalid;
    alignas(4) uint8_t data[512];
    if (!read(data, headerSize)) return Result::FileError;
    if (DspFrame::readU32LE(data) != magic ||
        DspFrame::readU32LE(data + versionOffset) != 1 ||
        DspFrame::readU32LE(data + payloadSizeOffset) != NAM_IMAGE_BYTES - headerSize)
        return Result::Invalid;
    const uint32_t expected = DspFrame::readU32LE(data + crcOffset);
    uint32_t payload = UINT32_MAX;
    crc = extendCrc32(UINT32_MAX, data, headerSize);
    unsigned remaining = NAM_IMAGE_BYTES - headerSize;
    while (remaining) {
        const unsigned n = remaining < sizeof data ? remaining : sizeof data;
        if (!read(data, n)) return Result::FileError;
        crc = extendCrc32(crc, data, n);
        payload = extendCrc32(payload, data, n);
        remaining -= n;
    }
    crc ^= UINT32_MAX;
    if ((payload ^ UINT32_MAX) != expected) return Result::Invalid;
    return rewind() ? Result::Sending : Result::FileError;
}

class Transfer {
    Link& link;
    const uint16_t id;
    const uint32_t crc;
    Request request = {};
    Status status = {};

    bool send(uint8_t parameter)
    {
        request.parameter = parameter;
        if (parameter != NAM_STATUS) {
            const unsigned fields = wire_length(WIRE_NAM, parameter) - NAM_CRC_BYTES;
            DspFrame::writeU16LE(request.body + fields,
                checksum(WIRE_NAM, parameter, request.body, fields));
        }
        status = link.namTransaction(request);
        return status.valid && status.id == id && status.crc == crc;
    }

    Result finish(uint8_t command, uint8_t pending, uint8_t done, Result success)
    {
        // Each status query crosses the task queue and yields to regular controls.
        constexpr unsigned pollLimit = 2000;
        if (!send(command)) return Result::LinkError;
        for (unsigned attempt = 0; attempt < pollLimit; ++attempt) {
            if (status.state == done && status.next == NAM_CHUNKS) return success;
            if (status.state != pending)
                return status.error == NAM_BAD_IMAGE ? Result::Invalid : Result::DspError;
            if (!send(NAM_STATUS)) return Result::LinkError;
        }
        return Result::Timeout;
    }

public:
    Transfer(Link& port, uint16_t sessionId, uint32_t checksum)
        : link(port), id(sessionId), crc(checksum) {}

    Result run(Source& file, Progress& observer)
    {
        DspFrame::writeU16LE(request.body + NAM_ID_OFFSET, id);
        request.body[NAM_PROFILE_OFFSET] = NAM_PROFILE_FULL;
        DspFrame::writeU32LE(request.body + NAM_CRC32_OFFSET, crc);
        if (!send(NAM_BEGIN)) return Result::LinkError;
        if (status.state != NAM_RECEIVING || status.next != 0) return Result::DspError;
        for (unsigned index = 0; index < NAM_CHUNKS; ++index) {
            const unsigned remaining = NAM_IMAGE_BYTES - index * NAM_CHUNK_BYTES;
            const unsigned n = remaining < unsigned(NAM_CHUNK_BYTES) ? remaining : unsigned(NAM_CHUNK_BYTES);
            uint8_t* payload = request.body + NAM_PAYLOAD_OFFSET;
            if (!file.read(payload, n)) {
                send(NAM_ABORT);
                return Result::FileError;
            }
            for (unsigned i = n; i < NAM_CHUNK_BYTES; ++i) payload[i] = 0;
            DspFrame::writeU16LE(request.body + NAM_INDEX_OFFSET, index);
            constexpr unsigned maxRetries = 2;
            for (unsigned attempt = 0; ; ++attempt) {
                if (!send(NAM_DATA)) return Result::LinkError;
                if (status.state != NAM_RECEIVING) return Result::DspError;
                if (status.next == index + 1) break;
                if (status.next != index || attempt == maxRetries) {
                    send(NAM_ABORT);
                    return Result::LinkError;
                }
            }
            observer.progress(Result::Sending, (index + 1) * 100 / NAM_CHUNKS);
        }
        observer.progress(Result::Checking, 100);
        Result verified = finish(NAM_COMMIT, NAM_CHECKING, NAM_VERIFIED, Result::Switching);
        if (verified != Result::Switching) return verified;
        observer.progress(Result::Switching, 100);
        return finish(NAM_ACTIVATE, NAM_SWITCHING, NAM_PLAYING, Result::Playing);
    }
};

Result upload(Source& source, Link& link, uint16_t id, Progress& observer)
{
    if (!id) return Result::Invalid;
    uint32_t crc;
    observer.progress(Result::Reading, 0);
    Result result = source.prepare(crc);
    if (result != Result::Sending) return result;
    observer.progress(Result::Sending, 0);
    return Transfer(link, id, crc).run(source, observer);
}
}
#endif
