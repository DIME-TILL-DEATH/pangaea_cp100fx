#pragma once
#include "parameters.h"
#include "telemetry.h"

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
    void write(const Parameter& command, uint32_t nowMs);
    // One exchange per pass, true only for a fresh valid display reading.
    bool service(bool ready, uint32_t nowMs, uint8_t tap, Levels& levels);
};
}
