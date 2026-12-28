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
    uint8_t irValues[3] = {IR_MAX, IR_CENTER, 0};
    unsigned irKnown = 0, irDirty = 0;
    uint8_t gateValues[4] = {0, GATE_DEFAULT_THRESHOLD, GATE_DEFAULT_ATTACK, GATE_DEFAULT_DECAY};
    unsigned gateKnown = 0, gateDirty = 0;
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
    void bulkResult(const BulkRequest& request, const BulkStatus& status);
    void write(const Parameter& command, uint32_t nowMs);
    // One exchange per pass, true only for a fresh valid display reading.
    bool service(bool ready, uint32_t nowMs, uint8_t tap, Levels& levels);
};
}
