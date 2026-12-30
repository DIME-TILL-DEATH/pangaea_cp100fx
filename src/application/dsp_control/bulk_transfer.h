#pragma once
#include "wire.h"
#include <stdint.h>

namespace DspControl {
// Same frame geometry, distinct module IDs, object CRCs and lifecycle states.
// Single FileSystemTask producer; only TSharcTask touches SPI.
struct BulkRequest {
    uint8_t parameter;
    uint8_t body[NAM_DATA_BYTES];
    WireModule module = WIRE_NAM;
};
struct BulkStatus {
    uint16_t id, next;
    uint32_t crc;
    uint8_t state, error;
    bool valid;
};
class BulkLink {
public:
    virtual BulkStatus transaction(const BulkRequest& request) = 0;
};
bool sealBulk(BulkRequest& request);
BulkStatus exchangeBulk(const BulkRequest& request);
}
