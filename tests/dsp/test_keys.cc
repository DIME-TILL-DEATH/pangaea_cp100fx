#include "panel/layout.h"
#include <cassert>
#include <cstdio>
#include <vector>

struct Events {
    std::vector<unsigned> keys;
    unsigned clicks = 0;
    std::vector<TFSWNum> pressed, released, held;
    void keysEvents(TKeysEvents event) {
        const uint8_t values[] = {event.keyUp, event.keyDown, event.key1, event.key2,
                                  event.key3, event.key4, event.key5};
        for (unsigned i = 0; i < sizeof values; ++i) if (values[i]) keys.push_back(i);
    }
    void encoderEvents(TEncoderEvents event) { assert(event.pressed); ++clicks; }
    void fswSinglePressed(TFswEvents event) { pressed.push_back(event.fsw); }
    void fswDualPressed(TFswEvents event) { released.push_back(event.fsw); }
    void fswDualHolded(TFswEvents event) { held.push_back(event.fsw); }
};

int main()
{
    using namespace UserInput;
    Controls controls;
    Events events;
    uint32_t now = UINT32_MAX - 10;
    auto direct = [&](unsigned down, unsigned duration) {
        for (unsigned i = 0; i < duration; i += 5, now += 5)
            controls.update(Panel::directKeys(~down ^ (now & 16)), now, 0, events);
    };
    direct(1u << 2, 15); // short pulse on active SB4
    direct(0, 25);
    assert(events.keys.empty());
    for (unsigned key = 0; key < 4; ++key) {
        direct(1u << key, 25);
        assert(events.keys.size() == (key < 2 ? 0u : key - 1u)); // before release
        direct(1u << key, 1800);
        direct(0, 25);
    }
    assert((events.keys == std::vector<unsigned>{1,0}));
    const uint16_t encoder = bit(Control::Encoder);
    controls.update({encoder,encoder,0}, now, 0, events);
    controls.update({encoder,encoder,0}, now + 20, 0, events);
    assert(events.clicks == 1);

    events.keys.clear();
    auto serial = [&](unsigned down, unsigned duration) {
        for (unsigned i = 0; i < duration; i += 10, now += 10)
            controls.update(Panel::serialKeys(~down), now, 127, events);
    };
    for (unsigned position : {14,3,13,12,11,6,5}) {
        serial(1u << position, 60);
        serial(0, 60);
    }
    assert((events.keys == std::vector<unsigned>{0,1,2,3,4,5,6}));
    serial(1u << 3, 10);
    controls.update({}, now += 100, 127, events); // no new DMA word
    assert(events.keys.size() == 7);
    serial(0, 60);
    const unsigned up = 1u << 14, confirm = 1u << 7;
    serial(up, 60);
    serial(up | confirm, 100);
    serial(up, 60);
    assert(events.keys.size() == 8 && events.keys.back() == 0);
    assert(events.released.size() == 1 && events.released.front() == FSW_CONFIRM);
    now = UINT32_MAX - 125;
    serial((1u << 8) | (1u << 2), 1500);
    serial(0, 60);
    assert((events.held == std::vector<TFSWNum>{FSW_DOWN,FSW_UP}));
    assert(events.released.size() == 1 && events.pressed.size() == 3);
    puts("User input: direct keys, shift register, encoder and footswitches PASS");
}
