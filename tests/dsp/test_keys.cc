#include "dev_keys.h"
#include <cassert>
#include <cstdio>
#include <vector>

int main()
{
    using DevKeys::Action;
    DevKeys::Panel panel = {};
    std::vector<Action> events;
    uint32_t ms = UINT32_MAX - 100;
    auto scan = [&](unsigned pressed, unsigned duration) {
        for (unsigned i = 0; i < duration; i += 5, ms += 5) {
            // Toggle PA4 (flash), PC4/PC5 (rotation) independently.
            const uint16_t a = ~pressed ^ (ms & 16);
            const uint16_t c = ~((pressed & 16) << 2) ^ (ms & 48);
            panel.scan(a, c, ms, [&](Action action) { events.push_back(action); });
        }
    };
    scan(0, 50);
    scan(15, 15);
    scan(0, 30);
    assert(events.empty());
    for (unsigned key = 1; key <= 16; key <<= 1) {
        scan(key, 75);
        scan(0, 10);
        scan(key, 5);
        scan(0, 50);
    }
    assert((events == std::vector<Action>{Action::Up, Action::Down, Action::Master,
                                        Action::System, Action::Encoder}));
    events.clear();
    for (unsigned key = 1; key <= 16; key <<= 1) {
        scan(key, 1800);
        scan(0, 30);
    }
    assert((events == std::vector<Action>{Action::Attenuator, Action::Eq, Action::Tuner,
                                        Action::System, Action::Encoder}));
    events.clear();
    scan(1, 50); scan(17, 100); scan(1, 50); scan(0, 50);
    assert((events == std::vector<Action>{Action::Encoder, Action::Up}));
    puts("DEV_BOARD buttons PASS");
}
