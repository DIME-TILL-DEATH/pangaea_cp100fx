#ifdef __MONO_MOD__
#include "session.h"
#include "codec.h"
#ifdef __DEV_BOARD__
#include "frame.h"
#endif

namespace DspControl {
constexpr uint32_t retryMs = 50, qualifyMs = 6;

void Session::disconnect()
{
    CODEC_Service(false);
    online = false;
    phase = Phase::Offline;
    irDirty = irKnown;
}

#ifdef __DEV_BOARD__
const char* Session::startupTimeout() const
{
    switch (phase) {
    case Phase::Qualify: return "DSP INFO timeout";
    case Phase::Apply: return "MASTER timeout";
    case Phase::Codec: return "CODEC start timeout";
    case Phase::Ready: return "DSP LOAD timeout";
    default: return "DSP READY timeout";
    }
}
#endif

bool Session::failed(uint32_t now)
{
#ifdef __DEV_BOARD__
    if (!startupFailure) {
        switch (phase) {
        case Phase::Qualify:
            startupFailure = DspFrame::lastError() ? "DSP INFO error" : "DSP BAD INFO";
            break;
        case Phase::Apply: startupFailure = "MASTER error"; break;
        case Phase::Ready: startupFailure = online ? "DSP link error" : "DSP LOAD error"; break;
        default: startupFailure = "DSP link error"; break;
        }
    }
#endif
    disconnect();
    ++errors;
    phase = Phase::Backoff;
    since = now;
    return false;
}

void Session::write(const Parameter& command, uint32_t now)
{
    if (command.module == WIRE_IR) {
        if (validate(command) != SubmitResult::Valid) return;
        const unsigned bit = 1u << command.address;
        irValues[command.address] = uint8_t(command.value);
        irKnown |= bit;
        irDirty |= bit;
        return; // service owns the same frame transport, including reconnect
    }
    requested.apply(command);
    // During startup and reconnect the Apply/Codec phases restore this snapshot.
    if (phase != Phase::Ready || !requested.differsFrom(sent)) return;
    if (!sendChanges(requested, sent)) {
        failed(now);
        return;
    }
    sent = requested;
}

bool Session::service(bool ready, uint32_t now, uint8_t tap, Levels& levels)
{
    if (!ready) {
#ifdef __DEV_BOARD__
        if (!startupFailure && (phase == Phase::Apply || phase == Phase::Codec ||
                                phase == Phase::Ready))
            startupFailure = "DSP READY lost";
#endif
        disconnect();
        return false;
    }
    switch (phase) {
    case Phase::Backoff:
        if (now - since < retryMs) return false;
        // fall through
    case Phase::Offline:
        phase = Phase::Qualify;
        since = now;
        return false;
    case Phase::Qualify:
        if (now - since < qualifyMs) return false;
        if (!probe()) return failed(now);
        phase = Phase::Apply;
        return false;
    case Phase::Apply:
        if (!setVolume(requested)) return failed(now);
        sent = requested;
        phase = Phase::Codec;
        return false;
    case Phase::Codec:
        if (requested.differsFrom(sent)) {
            CODEC_Service(false);
            phase = Phase::Apply;
            return false;
        }
        if (!CODEC_Service(true)) return false;
        phase = Phase::Ready;
        ++sessions;
        telemetry.restart(now);
        return false;
    case Phase::Ready:
        break;
    }
    if (online && irDirty) {
        for (uint8_t p = IR_VOLUME; p <= IR_ENABLE; ++p) {
            const unsigned bit = 1u << p;
            if (!(irDirty & bit)) continue;
            if (!writeParameter({WIRE_IR, p, Width::U8, irValues[p]})) return failed(now);
            irDirty &= ~bit;
            return false;
        }
    }
    const Poll result = telemetry.poll(now, tap, levels);
    if (result == Poll::Error) return failed(now);
    if (result == Poll::Loaded) online = true;
    return result == Poll::UpdatedLevels;
}
}
#endif
