#include "backend.h"
#if CP100FX_DSP3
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
    telemetry.invalidateMemory();
    phase = Phase::Offline;
    pendingSlot = WIRE_SLOT_COUNT;
    for (auto& slot : slots) {
        slot.dirty = slot.known;
        slot.sequenceKnown = slot.blocked = false;
        slot.status = uint32_t(SLOT_PENDING) << 16;
    }
    // A NAM image is not replayable from scalar state after DSP reset.
    slots[SLOT_NAM].known &= ~(uint64_t(1) << SLOT_ENABLE);
    slots[SLOT_NAM].dirty &= ~(uint64_t(1) << SLOT_ENABLE);
    namState = 0;
    cpu = -1;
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

void Session::bulkResult(const BulkRequest& request, const BulkStatus& status)
{
    const uint16_t id = uint16_t(request.body[NAM_ID_OFFSET]) |
                        (uint16_t(request.body[NAM_ID_OFFSET + 1]) << 8);
    if (request.module != WIRE_NAM || !status.valid || !id || status.id != id) return;
    if ((request.parameter == NAM_ACTIVATE || request.parameter == NAM_STATUS) &&
        status.state == NAM_PLAYING && status.next == NAM_CHUNKS) namState = 2;
    else if (status.state == NAM_SWITCHING ||
             (status.state == NAM_FAILED &&
              (status.error == NAM_LOAD_FAILED || status.error == NAM_AUDIO_FAILED)))
        namState = 0;
}

static uint64_t bitFor(unsigned parameter) { return uint64_t(1) << parameter; }

void Session::finishSlot(unsigned slot, uint8_t parameter, uint16_t value, const SlotStatus& status)
{
    auto& s = slots[slot];
    s.status = (uint32_t(status.result) << 16) | status.boundType;
    if (status.result == SLOT_OK) {
        if (s.values[parameter] == value) s.dirty &= ~bitFor(parameter);
        if (parameter == SLOT_TYPE) s.blocked = false;
        if (slot == SLOT_NAM && parameter == SLOT_ENABLE) namState = value ? 2u : 1u;
    } else {
        // Preserve the desired value but stop replaying a rejected operation.
        // A subsequent explicit edit/type selection or reconnect may retry.
        if (s.values[parameter] == value) s.dirty &= ~bitFor(parameter);
        s.blocked = true;
        s.blockedParameter = parameter;
    }
}

bool Session::sendSlot(unsigned slot, uint8_t parameter, uint32_t now)
{
    auto& s = slots[slot];
    const auto address = static_cast<WireModule>(WIRE_SLOT_BASE + slot);
    SlotStatus status{};
    if (!s.sequenceKnown) {
        if (!readSlotStatus(address, status)) return failed(now);
        s.sequence = status.sequence;
        s.sequenceKnown = true;
    }
    const uint16_t value = s.values[parameter];
    const uint16_t expected = uint16_t(s.sequence + 1u);
    if (!writeParameter({address, parameter, Width::U16, value}) ||
        !readSlotStatus(address, status) || status.sequence != expected ||
        status.parameter != parameter || status.value != value)
        return failed(now);
    s.sequence = status.sequence;
    if (parameter == SLOT_TYPE && status.result == SLOT_OK && status.boundType != value)
        return failed(now);
    s.status = (uint32_t(status.result) << 16) | status.boundType;
    if (status.result == SLOT_PENDING && parameter == SLOT_TYPE) {
        pendingSlot = uint8_t(slot);
        pendingType = value;
        pendingSince = now;
    } else finishSlot(slot, parameter, value, status);
    return true;
}

bool Session::pollSlot(uint32_t now)
{
    const unsigned slot = pendingSlot;
    auto& s = slots[slot];
    SlotStatus status{};
    if (now - pendingSince >= 1000u ||
        !readSlotStatus(static_cast<WireModule>(WIRE_SLOT_BASE + slot), status) ||
        status.sequence != s.sequence || status.parameter != SLOT_TYPE || status.value != pendingType)
        return failed(now);
    if (status.result == SLOT_PENDING) return true;
    if (status.result == SLOT_OK && status.boundType != pendingType) return failed(now);
    pendingSlot = WIRE_SLOT_COUNT;
    finishSlot(slot, SLOT_TYPE, pendingType, status);
    // If a later type was queued during retirement it must run before any
    // of its local parameters, even when the previous assignment failed.
    if (s.values[SLOT_TYPE] != pendingType) s.blocked = false;
    return true;
}

void Session::selectType(uint8_t slot, uint16_t type, bool enabled, uint32_t now)
{
    if (!wire_type_allowed(slot, type) || (type == TYPE_NONE && enabled)) return;
    const auto address = static_cast<WireModule>(WIRE_SLOT_BASE + slot);
    write({address, SLOT_TYPE, Width::U16, type}, now);
    write({address, SLOT_ENABLE, Width::U16, uint16_t(enabled)}, now);
}

void Session::write(const Parameter& command, uint32_t now)
{
    if (validate(command) != SubmitResult::Valid) return;
    if (wire_is_slot(command.module)) {
        const unsigned slot = unsigned(command.module) - WIRE_SLOT_BASE;
        auto& s = slots[slot];
        const unsigned parameter = command.address;
        if (slot == SLOT_NAM && parameter == SLOT_ENABLE && (!online || !namLoaded())) return;
        if (parameter == SLOT_TYPE) {
            // Different type: drop old type-local commands before publication.
            if (!(s.known & bitFor(SLOT_TYPE)) || s.values[SLOT_TYPE] != command.value) {
                s.known = s.dirty = bitFor(SLOT_TYPE) | bitFor(SLOT_ENABLE);
                s.values[SLOT_ENABLE] = 0;
            }
            s.blocked = false;
        }
        if (s.blocked && parameter == s.blockedParameter) s.blocked = false;
        if (s.blocked && s.blockedParameter == SLOT_TYPE && (s.known & bitFor(SLOT_TYPE)) &&
            parameter == SLOT_ENABLE && command.value) {
            s.blocked = false;
            s.dirty |= bitFor(SLOT_TYPE);
        }
        s.values[parameter] = command.value;
        s.known |= bitFor(parameter);
        s.dirty |= bitFor(parameter);
        // Keep the existing responsive IR and NAM scalar path; gate and
        // assignable slots use bounded/coalesced foreground delivery.
        if (online && !s.blocked && pendingSlot == WIRE_SLOT_COUNT && parameter != SLOT_TYPE &&
            (slot == SLOT_IR || slot == SLOT_NAM)) sendSlot(slot, uint8_t(parameter), now);
        return;
    }
    if (command.module == WIRE_SYSTEM) {
        // The current profile is the only supported mode; no speculative switch.
        if (online) {
            uint16_t active = 0, result = 0;
            if (!writePresetMode(command.value, active, result)) failed(now);
        }
        return;
    }
    requested.apply(command);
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
    if (online && pendingSlot != WIRE_SLOT_COUNT) {
        pollSlot(now);
        return false;
    }
    if (online) {
        for (unsigned slot = 0; slot < A2FULL_SLOT_COUNT; ++slot) {
            auto& s = slots[slot];
            if (!s.dirty) continue;
            if (s.dirty & bitFor(SLOT_TYPE)) {
                sendSlot(slot, SLOT_TYPE, now);
                return false;
            }
            if (s.blocked) continue;
            for (unsigned parameter = SLOT_LOCAL_BASE; parameter < SLOT_SCALAR_COUNT; ++parameter) {
                if (s.dirty & bitFor(parameter)) {
                    sendSlot(slot, uint8_t(parameter), now);
                    return false;
                }
            }
            if (s.dirty & bitFor(SLOT_ENABLE)) {
                sendSlot(slot, SLOT_ENABLE, now);
                return false;
            }
        }
    }
    const Poll result = telemetry.poll(now, tap, levels);
    if (result == Poll::Error) return failed(now);
    if (result == Poll::Loaded) {
        online = true;
        const Performance& load = telemetry.load;
        if (load.budget && load.windows) {
            const uint64_t percent = (uint64_t(load.average) * 100u + load.budget / 2u) / load.budget;
            cpu = percent > 999u ? 1000 : int(percent);
        } else cpu = -1;
    }
    return result == Poll::UpdatedLevels;
}
}
#endif
