#ifdef __MONO_MOD__
#include "ir_transfer.h"
#include "frame.h"
#include "../nam/crc32.h"

namespace Ir {
Result upload(const uint8_t* pcm, unsigned bytes, DspControl::BulkLink& link, uint16_t id)
{
    if (!pcm || bytes != IR_IMAGE_BYTES || !id) return Result::Invalid;
    const uint32_t crc = Nam::extendCrc32(UINT32_MAX, pcm, bytes) ^ UINT32_MAX;
    DspControl::BulkRequest request = {};
    request.module = WIRE_IR;
    DspControl::BulkStatus status = {};
    auto send = [&](uint8_t p) {
        request.parameter = p;
        if (!DspControl::sealBulk(request)) return false;
        status = link.transaction(request);
        return status.valid && status.id == id && status.crc == crc;
    };
    DspFrame::writeU16LE(request.body + NAM_ID_OFFSET, id);
    request.body[NAM_PROFILE_OFFSET] = IR_PCM24;
    DspFrame::writeU32LE(request.body + NAM_CRC32_OFFSET, crc);
    if (!send(IR_BEGIN)) return Result::LinkError;
    if (status.state != IR_RECEIVING || status.next != 0) return Result::DspError;
    for (unsigned index = 0; index < IR_CHUNKS; ++index) {
        DspFrame::writeU16LE(request.body + NAM_INDEX_OFFSET, index);
        for (unsigned i = 0; i < NAM_CHUNK_BYTES; ++i)
            request.body[NAM_PAYLOAD_OFFSET+i] = pcm[index*NAM_CHUNK_BYTES+i];
        for (unsigned attempt = 0; ; ++attempt) {
            if (!send(IR_DATA)) return Result::LinkError;
            if (status.state != IR_RECEIVING) return Result::DspError;
            if (status.next == index+1) break;
            if (status.next != index || attempt == 2) {
                send(IR_ABORT); return Result::LinkError;
            }
        }
    }
    if (!send(IR_COMMIT)) return Result::LinkError;
    if (status.state != IR_VERIFIED || status.next != IR_CHUNKS)
        return status.error == IR_BAD_IMAGE ? Result::Invalid : Result::DspError;
    if (!send(IR_ACTIVATE)) return Result::LinkError;
    for (unsigned poll = 0; poll < 2000; ++poll) {
        if (status.state == IR_PLAYING && status.next == IR_CHUNKS) return Result::Playing;
        if (status.state != IR_SWITCHING) return Result::DspError;
        if (!send(IR_STATUS)) return Result::LinkError;
    }
    return Result::Timeout;
}
}
#endif
