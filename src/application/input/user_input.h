#pragma once
#include "events.h"

namespace UserInput {
enum class Control : uint8_t {
    Up, Down, Key1, Key2, Key3, Key4, Key5, Encoder,
    FootDown, FootConfirm, FootUp, Count
};

constexpr unsigned controlCount = static_cast<unsigned>(Control::Count);
constexpr uint16_t bit(Control control)
{
    return 1u << static_cast<unsigned>(control);
}

// A set bit always means pressed. Only bits in fresh have a new observation.
struct TUserInputState {
    uint16_t pressed;
    uint16_t fresh;
    uint16_t debounceMs;
};

struct Contact {
    bool stable = false;
    bool candidate = false;
    uint32_t changedAt = 0;

    bool update(bool down, uint32_t now, uint16_t debounceMs)
    {
        if (down != candidate) {
            candidate = down;
            changedAt = now;
        }
        if (stable == candidate || now - changedAt < debounceMs) return false;
        stable = candidate;
        return true;
    }
};

// The original FSW_SPEED setting represented TIM3 ticks on the 84 MHz APB1 timer.
inline uint32_t footHoldMs(uint8_t speed)
{
    constexpr uint32_t ticksAtSlowest = 65536u - 55000u;
    constexpr uint32_t speedRange = 8000u;
    constexpr uint32_t prescaler = 8192u;
    constexpr uint32_t clocksPerMs = 84000u;
    const uint32_t bounded = speed > 127 ? 127 : speed;
    const uint32_t ticks = ticksAtSlowest - speedRange * bounded / 127u;
    return (ticks * prescaler + clocksPerMs - 1) / clocksPerMs;
}

class Controls {
    Contact contacts[controlCount];
    struct Footswitch {
        uint32_t pressedAt = 0;
        uint32_t duration = 0;
        bool pending = false;
    } feet[3];

    static TFSWNum footNumber(Control control)
    {
        switch (control) {
        case Control::FootDown: return FSW_DOWN;
        case Control::FootConfirm: return FSW_CONFIRM;
        case Control::FootUp: return FSW_UP;
        default: return FSW_NONE;
        }
    }

    template<class Sink>
    static void press(Control control, Sink& sink)
    {
        TKeysEvents keys = {};
        switch (control) {
        case Control::Up: keys.keyUp = 1; break;
        case Control::Down: keys.keyDown = 1; break;
        case Control::Key1: keys.key1 = 1; break;
        case Control::Key2: keys.key2 = 1; break;
        case Control::Key3: keys.key3 = 1; break;
        case Control::Key4: keys.key4 = 1; break;
        case Control::Key5: keys.key5 = 1; break;
        case Control::Encoder: {
            TEncoderEvents button = {};
            button.pressed = 1;
            sink.encoderEvents(button);
            return;
        }
        default: return;
        }
        sink.keysEvents(keys);
    }

public:
    template<class Sink>
    void update(const TUserInputState& state, uint32_t now, uint8_t speed, Sink& sink)
    {
        for (unsigned index = 0; index < controlCount; ++index) {
            const Control control = static_cast<Control>(index);
            const uint16_t mask = bit(control);
            if (!(state.fresh & mask)) continue;
            const bool down = (state.pressed & mask) != 0;
            const uint16_t debounce = control == Control::Encoder ? 20u : state.debounceMs;
            if (!contacts[index].update(down, now, debounce)) continue;
            const TFSWNum number = footNumber(control);
            if (number == FSW_NONE) {
                if (down) press(control, sink);
                continue;
            }
            Footswitch& foot = feet[number];
            if (down) {
                foot.pressedAt = now;
                foot.duration = footHoldMs(speed);
                foot.pending = true;
                sink.fswSinglePressed({number});
            } else if (foot.pending) {
                foot.pending = false;
                if (now - foot.pressedAt >= foot.duration) sink.fswDualHolded({number});
                else sink.fswDualPressed({number});
            }
        }
        for (unsigned i = 0; i < sizeof feet / sizeof feet[0]; ++i) {
            Footswitch& foot = feet[i];
            if (foot.pending && now - foot.pressedAt >= foot.duration) {
                foot.pending = false;
                sink.fswDualHolded({static_cast<TFSWNum>(i)});
            }
        }
    }
};
}
