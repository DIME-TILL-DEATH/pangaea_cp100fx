#pragma once
#include "../../input/user_input.h"

namespace Panel {
using UserInput::Control;
using UserInput::TUserInputState;
using UserInput::bit;

struct ContactPin {
    Control control;
    uint8_t position;
};

template<unsigned N>
inline TUserInputState decode(uint16_t active, const ContactPin (&pins)[N], uint16_t debounceMs)
{
    TUserInputState state = {0, 0, debounceMs};
    for (const auto& pin : pins) {
        state.fresh |= bit(pin.control);
        if (active & (1u << pin.position)) state.pressed |= bit(pin.control);
    }
    return state;
}

inline TUserInputState directKeys(uint16_t portA)
{
    // DEV_BOARD: SB4=Down, SB5=Up. SB2 is nonfunctional on the test board;
    // SB3 is left unused for now. PA4 remains DataFlash CS.
    static constexpr ContactPin pins[] = {
        {Control::Down, 2}, {Control::Up, 3}
    };
    return decode(~portA, pins, 20);
}

inline TUserInputState serialKeys(uint16_t word)
{
    // USART2 packing of the two 74HC165s. All connected switches are active low.
    static constexpr ContactPin pins[] = {
        {Control::Up, 14}, {Control::Down, 3}, {Control::Key1, 13},
        {Control::Key2, 12}, {Control::Key3, 11}, {Control::Key4, 6}, {Control::Key5, 5},
        {Control::FootDown, 8}, {Control::FootConfirm, 7}, {Control::FootUp, 2}
    };
    return decode(~word, pins, 50);
}
}
