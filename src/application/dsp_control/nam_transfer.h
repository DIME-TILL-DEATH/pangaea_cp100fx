#pragma once
#include "wire.h"
#include <stdint.h>

namespace Nam {
enum class Result : uint8_t {
    NoCard, NoDirectory, Empty, Selected, Reading, Sending, Checking,
    Switching, Playing, FileError, Invalid, LinkError, DspError, Timeout
};

struct Request {
    uint8_t parameter;
    uint8_t body[NAM_DATA_BYTES];
};

struct Status {
    uint16_t id, next;
    uint32_t crc;
    uint8_t state, error;
    bool valid;
};

// Called only by TSharcTask, on an established session.
Status exchange(const Request& request);

class Source {
public:
    virtual uint32_t size() const = 0;
    virtual bool read(uint8_t* dest, unsigned size) = 0;
    virtual bool rewind() = 0;
    virtual void progress(Result state, unsigned percent) = 0;
};

class Link {
public:
    virtual Status namTransaction(const Request& request) = 0;
};

// One producer, one bounded request in flight. Id zero is reserved.
Result upload(Source& source, Link& link, uint16_t id);
}
