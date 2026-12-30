#pragma once
#include "parameters.h"
#include "telemetry.h"
#include "bulk_transfer.h"

namespace DspControl {
// Owned by TSharcTask for the lifetime of the MCU, including SHARC-only resets.
class Session {
    enum class Phase { Offline, Qualify, Apply, Codec, Ready, Backoff };
    Phase phase = Phase::Offline;
    uint32_t since = 0;
    MasterSettings requested = {MASTER_MAX, MASTER_MAX};
    MasterSettings sent = {};
    // Delivery/replay cache, owned exclusively by the existing SharcTask.
    // UI owns requested model; queue entries are immutable value copies.
    struct SlotDelivery {
        uint16_t values[SLOT_SCALAR_COUNT]{};
        uint64_t known = 0, dirty = 0;
        uint16_t sequence = 0;
        bool sequenceKnown = false, blocked = false;
        uint8_t blockedParameter = SLOT_TYPE;
        volatile uint32_t status = 0; // low 16 bound type, high 16 result
    } slots[WIRE_SLOT_COUNT];
    uint8_t pendingSlot = WIRE_SLOT_COUNT;
    uint16_t pendingType = TYPE_NONE;
    uint32_t pendingSince = 0;
    bool sendSlot(unsigned slot, uint8_t parameter, uint32_t now);
    bool pollSlot(uint32_t now);
    void finishSlot(unsigned slot, uint8_t parameter, uint16_t value, const SlotStatus& status);
    // Single-word snapshots, written only by TSharcTask and read by UI.
    volatile unsigned namState = 0; // 0 unavailable, 1 loaded/off, 2 loaded/on
    volatile int cpu = -1;
    void disconnect();
    bool failed(uint32_t now);
public:
    bool online = false;
    uint32_t sessions = 0, errors = 0;
    Telemetry telemetry;
#ifdef __DEV_BOARD__
    const char* startupFailure = nullptr;
    const char* startupTimeout() const;
#endif
    bool namLoaded() const { return namState != 0; }
    bool namEnabled() const { return namState == 2; }
    int cpuPercent() const { return cpu; }
    uint32_t slotStatus(unsigned slot) const { return slot < WIRE_SLOT_COUNT ? slots[slot].status : uint32_t(SLOT_UNSUPPORTED) << 16; }
    void bulkResult(const BulkRequest& request, const BulkStatus& status);
    void write(const Parameter& command, uint32_t nowMs);
    void selectType(uint8_t slot, uint16_t type, bool enabled, uint32_t nowMs);
    // One exchange per pass, true only for a fresh valid display reading.
    bool service(bool ready, uint32_t nowMs, uint8_t tap, Levels& levels);
};
}
