#pragma once
#include <stdint.h>

// PN_EB_V1A has four panel keys for seven menu actions. Each contact has
// independent debounce. Emit either the short or the long action, once.
namespace DevKeys {
enum class Action { None, Up, Down, Master, System, Attenuator, Eq, Tuner, Encoder };

struct Button {
    bool stable, candidate, delivered;
    uint32_t changed, pressed;

    Action sample(bool down, uint32_t ms, Action tap, Action hold)
    {
        if (down != candidate) {
            candidate = down;
            changed = ms;
        }
        if (candidate != stable && ms - changed >= 20u) {
            stable = candidate;
            if (!stable) return delivered ? Action::None : tap;
            pressed = changed;
            delivered = hold == Action::None;
            if (delivered) return tap;
        }
        if (stable && down && !delivered && ms - pressed >= 600u) {
            delivered = true;
            return hold;
        }
        return Action::None;
    }
};

struct Panel {
    Button buttons[5];
    template<class Emit>
    void scan(uint16_t portA, uint16_t portC, uint32_t ms, Emit emit)
    {
        const Action tap[] = {Action::Up, Action::Down, Action::Master,
                              Action::System, Action::Encoder};
        const Action hold[] = {Action::Attenuator, Action::Eq, Action::Tuner,
                               Action::None, Action::None};
        // BUT1..4 = PA0..3, ENC_BUT = PC6. External pull-ups, closed to GND.
        const unsigned pins = (portA & 15u) | ((portC & (1u << 6)) >> 2);
        for (unsigned i = 0; i < 5; ++i) {
            Action action = buttons[i].sample(!(pins & (1u << i)), ms, tap[i], hold[i]);
            if (action != Action::None) emit(action);
        }
    }
};
}
