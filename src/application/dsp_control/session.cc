#ifdef __MONO_MOD__
#include "session.h"
#include "codec.h"

namespace DspControl {
constexpr uint32_t retryMs = 50, qualifyMs = 6;

void Session::disconnect()
{
    CODEC_Service(false);
    online = false;
    phase = Phase::Offline;
}

bool Session::failed(uint32_t now)
{
    disconnect();
    ++errors;
    phase = Phase::Backoff;
    since = now;
    return false;
}

bool Session::service(bool ready, uint32_t now, uint8_t tap, Levels& levels)
{
    if (!ready) {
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
        pollNext = false;
        return false;
    case Phase::Ready:
        break;
    }
    // Give telemetry a turn even during continuous pedal movement.
    if (!pollNext && requested.differsFrom(sent)) {
        if (!sendChanges(requested, sent)) return failed(now);
        sent = requested;
        pollNext = true;
        return false;
    }
    pollNext = false;
    const Poll result = telemetry.poll(now, tap, levels);
    if (result == Poll::Error) return failed(now);
    if (result == Poll::Loaded) online = true;
    return result == Poll::UpdatedLevels;
}
}
#endif
