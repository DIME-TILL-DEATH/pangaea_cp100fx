#pragma once
#include "appdefs.h"
#include "../../../src/include/start_events.h"
#include "module_parameter.h"
#include <cassert>
#include <cstring>
#include <deque>
#include <vector>

// The device headers pull in the target SDK and drivers. Only model the interfaces used here.
#define __DISPLAY_TASK_H__
namespace kgp_sdk_libc { using std::memcpy; }
using BaseType_t = int;
constexpr int pdFALSE = 0, portTICK_PERIOD_MS = 1;
inline int cortex_isr_num() { return 0; }
struct TScheduler { static void Yeld() { assert(false); } };
struct TTask { virtual void Code() = 0; void Suspend() { assert(false); } };
void beforePoll();

class TQueue {
    unsigned capacity, size;
    std::deque<std::vector<uint8_t>> items;
public:
    enum TQueueSendResult { qsrPass, qsrQueueFull };
    TQueue(unsigned n, unsigned bytes) : capacity(n), size(bytes) {}
    bool IsCreated() const { return true; }
    unsigned MessagesWaiting() const { return items.size(); }
    TQueueSendResult SendToBack(void* data, unsigned) {
        if (items.size() == capacity) return qsrQueueFull;
        const auto* p = static_cast<uint8_t*>(data);
        items.emplace_back(p, p + size);
        return qsrPass;
    }
    TQueueSendResult SendToBackFromISR(void* data, int*) { return SendToBack(data, 0); }
    void Receive(void* target, unsigned wait) {
        if (wait) beforePoll();
        if (items.empty()) return;
        std::memcpy(target, items.front().data(), size);
        items.pop_front();
    }
};

namespace Preset {
struct TModulesData {
    uint8_t attenuator;
    struct { uint8_t gate; } switches;
    struct { uint8_t threshold, attack, decay; } gate;
};
}
struct Model { Preset::TModulesData paramData; };
extern Model currentPreset;
enum { ENABLE_MASTER_EQ, ENABLE_GATE, ENABLE_CAB };
namespace System {
enum { MASTER_VOLUME, PHONES_VOLUME, ATTENUATOR, ATTENUATOR_MODE, MASTER_EQ_ON, MASTER_EQ_LOW,
       MASTER_EQ_MID, MASTER_EQ_HIGH, MASTER_EQ_FREQ_LO, MASTER_EQ_FREQ_HI, COUNT };
}
extern uint8_t sys_para[System::COUNT];
extern uint16_t mstEqMidFreq;
void EEPROM_DelayedSaveSystemData();
struct Display {
    void PotWrite() {}
    uint8_t meterTap() { return 0; }
    void showLevels(uint8_t, uint16_t, uint16_t) {}
};
extern Display* DisplayTask;
// TTranslator uses SDK allocator names. Keep the actual token maps and parser.
#include <cstdlib>
#include <string>
#include <memory>
namespace kgp_sdk_libc {
using std::abort;
using std::memset;
using std::strcpy;
using std::strlen;
using std::strtol;
}
using emb_string = std::string;
template<class T> using KgpAllocator = std::allocator<T>;
struct KgpCompare {
    bool operator()(const char* a, const char* b) const { return std::strcmp(a,b) < 0; }
    bool operator()(char a, char b) const { return a < b; }
};
inline void kprint(int (*)(int), int, const char*, int*) { assert(false); }
struct UiQueue {
    setter_handler_t last = nullptr;
    void setParam(setter_handler_t handler, uint32_t value) {
        last = handler;
        handler(value);
    }
};
extern UiQueue* UITask;
void console_printf(const char* format, ...);

constexpr unsigned portMAX_DELAY = ~0u;
#ifdef __MONO_MOD__
using EventGroupHandle_t = unsigned;
void xEventGroupSync(EventGroupHandle_t, unsigned, unsigned, unsigned);
#ifdef __DEV_BOARD__
void xEventGroupSetBits(EventGroupHandle_t, unsigned);
#endif
#else
static_assert(EVENT_ALL_TASK_STARTED == 0xff, "STEREO keeps eight participants");
#endif
#ifdef __STEREO_MOD__
namespace System { void setStartupValues(); }
void DSP_SendParameter(dsp_module_address_t, uint8_t, uint8_t);
void DSP_SendPrimaryData(uint8_t*, uint8_t*, Preset::TModulesData*, uint8_t);
void DSP_SendCab2Data(uint8_t*, uint8_t);
#endif
namespace kgp_sdk_libc { using std::strcmp; }
inline void taskENTER_CRITICAL() {}
inline void taskEXIT_CRITICAL() {}
