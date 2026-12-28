#pragma once
#ifdef __MONO_MOD__
#include "appdefs.h"
#include "ff.h"
#include "../dsp_control/nam_transfer.h"

namespace Nam {
enum class Action { Open, Previous, Next, Load };
struct Timing {
    uint32_t prepareMs, sendMs, dspMs;
    uint32_t totalMs() const { return prepareMs + sendMs + dspMs; }
};
struct View {
    Result state;
    unsigned percent;
    char name[41];
    bool json;
    Timing timing;
};

// Only FileSystemTask traverses FatFs. UI receives a short copy by value.
class Library {
    char selected[_MAX_LFN + 1] = {};
    View display = {};
    uint16_t generation = 0;
    volatile bool removed = true;
    Result browse(Action action);
    Result load(Link& link, Timing& timing);
    void publish(Result result, Timing timing = {});
public:
    View view() const;
    void progress(Result result, unsigned percent);
    void mounted() { removed = false; }
    void cancelRead() { removed = true; }
    bool cardPresent() const { return !removed; }
    void unmount();
    void perform(Action action, Link& link);
};
}
#endif
