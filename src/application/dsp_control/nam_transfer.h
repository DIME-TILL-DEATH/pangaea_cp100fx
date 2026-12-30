#pragma once
#include "bulk_transfer.h"
#include <stdint.h>

namespace Nam {
enum class Result : uint8_t {
    NoCard, NoDirectory, Empty, Selected, Reading, Sending, Checking,
    Switching, Playing, FileError, Invalid, LinkError, DspError, Timeout,
    InvalidJson, NoFull, AmbiguousFull, NoMemory
};

using Request = DspControl::BulkRequest;
using Status = DspControl::BulkStatus;
using Link = DspControl::BulkLink;

// Existing NAM-specific callers share the same transport as IR.
inline Status exchange(const Request& request) { return DspControl::exchangeBulk(request); }

class Source {
public:
    // A prepared source yields exactly one N2P1 stream, starting at its header.
    virtual Result prepare(uint32_t& fileCrc) = 0;
    virtual bool read(uint8_t* dest, unsigned size) = 0;
};

class BinarySource : public Source {
public:
    Result prepare(uint32_t& fileCrc) override;
    virtual uint32_t size() const = 0;
    virtual bool rewind() = 0;
};

class Progress {
public:
    virtual void progress(Result state, unsigned percent) = 0;
};

// One producer, one bounded request in flight. Id zero is reserved.
Result upload(Source& source, Link& link, uint16_t id, Progress& progress);
}
