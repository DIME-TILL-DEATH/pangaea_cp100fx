#include "ir_setters.h"
#include "control_mock/platform.h"
#include "master_setters.h"
#include "gate_setters.h"
#include "parameter_setter.h"
#include "sharc_task.h"
#include "bus.h"
#include <cstdio>
#include <cstdarg>
extern "C" {
#include "audio/audio.h"
}

Model currentPreset;
uint8_t sys_para[System::COUNT];
uint16_t mstEqMidFreq;
Display display;
Display* DisplayTask = &display;
static TTranslator console;
static UiQueue ui;
UiQueue* UITask = &ui;
static const char* input;
static int receiveChar(int& c)
{
    if (!*input) return -1;
    return c = *input++;
}

static void receiveLine(const char* line)
{
    ui.last = nullptr;
    input = line;
    console.Process();
    assert(!*input);
}
static char reply[64];
static int saves;
void EEPROM_DelayedSaveSystemData() { ++saves; }
void console_printf(const char* format, ...)
{
    va_list args;
    va_start(args, format);
    vsnprintf(reply, sizeof reply, format, args);
    va_end(args);
}
EventGroupHandle_t startEventGroup = 1;
static bool synchronized;
void xEventGroupSync(EventGroupHandle_t group, unsigned bit, unsigned all, unsigned timeout)
{
    assert(!synchronized && group == startEventGroup);
    assert(bit == 0x100 && all == 0x1ff && timeout == portMAX_DELAY);
    synchronized = true;
}

#ifdef __DEV_BOARD__
static unsigned startupEvents;
void xEventGroupSetBits(EventGroupHandle_t group, unsigned bit)
{
    assert(synchronized && group == startEventGroup);
    assert(bit == EVENT_BIT_DSP_STARTUP_DONE && startupEvents++ == 0);
    assert(!SharcTask->startupError());
}
#endif

namespace DspBus {
bool init() { assert(synchronized); return true; }
bool audioReady() { return true; }
}

struct Finished {};
void beforePoll()
{
    using Result = TSharcTask::Result;
    static unsigned pass;
    ++ticks;
    auto& knob = *static_cast<uint8_t*>(MasterVolDesc.master.ptr);
    if (++pass == 200) {
#ifdef __DEV_BOARD__
        assert(startupEvents == 1);
#endif
        assert(cp100fx_get_master_volume() == 127 && knob == 127);
        assert(sys_para[System::MASTER_VOLUME] == 17 && !saves);
        assert(SharcTask->setParameter(DSP_ADDRESS_PRESET_VOLUME, 0, 7) == Result::Unsupported);
        assert(SharcTask->setParameter(WIRE_MASTER, WIRE_LEVEL, uint16_t(2)) == Result::WrongType);
        assert(SharcTask->setParameter(WIRE_MASTER, WIRE_PARAMS, uint16_t(2)) == Result::Unsupported);
        assert(SharcTask->setParameter(WIRE_NAM, NAM_ENABLE, uint8_t(1)) == Result::WrongType);
        assert(SharcTask->setParameter(WIRE_NAM, NAM_ENABLE, uint16_t(2)) == Result::OutOfRange);
        assert(SharcTask->setParameter(DSP_ADDRESS_GATE, GATE_THRESHOLD_POS, 128) == Result::OutOfRange);
        assert(SharcTask->setParameter(DSP_ADDRESS_GATE, 99, 0) == Result::Unsupported);
        assert(SharcTask->setParameter(DSP_ADDRESS_MODULES_ENABLE, ENABLE_GATE, 2) == Result::OutOfRange);
        assert(!SharcTask->namLoaded() && !SharcTask->namEnabled());
        receiveLine("    \r");
        assert(!ui.last);
        receiveLine("vl_ms 10000\r");
        assert(!ui.last && knob == 127);
        receiveLine("vl_ms zz\r");
        assert(!ui.last && knob == 127);
        receiveLine("vl_ms 2d\r");
        assert(ui.last == MasterVolDesc.master.setterHandler);
        assert(knob == 45 && !std::strcmp(reply, "vl_ms\r2d\n"));
        master_expression_setter(25);
    } else if (pass == 203) {
        assert(cp100fx_get_master_volume() == 45 && cp100fx_get_expression_volume() == 25);
        receiveLine("vl_ms 12c\r");
        assert(knob == 45 && saves == 1 && sys_para[System::MASTER_VOLUME] == 45);
        knob = 58;
        apply_descriptor(MasterVolDesc.master, 1, 0);
        assert(!std::strcmp(reply, "vl_ms\r3a\n") && saves == 2);
    } else if (pass == 206) {
        assert(cp100fx_get_master_volume() == 58);
        for (unsigned i = 0; i < 32; ++i)
            assert(SharcTask->setParameter(WIRE_MASTER, WIRE_EXPRESSION, uint8_t(i)) == Result::Queued);
        assert(SharcTask->setParameter(WIRE_MASTER, WIRE_LEVEL, uint8_t(9)) == Result::QueueFull);
        knob = 9;
        apply_descriptor(MasterVolDesc.master, 1, 0);
        assert(knob == 58 && !std::strcmp(reply, "vl_ms\r3a\n") && saves == 2);
    } else if (pass >= 207 && pass < 238) {
        assert(cp100fx_get_expression_volume() == pass - 207);
    } else if (pass == 238) {
        assert(cp100fx_get_master_volume() == 58 && cp100fx_get_expression_volume() == 31);
        receiveLine("ng_th 2a\r");
        assert(ui.last == GateDesc.threshold.setterHandler && ui.last == gate_threshold_setter);
        assert(currentPreset.paramData.gate.threshold == 42 && !std::strcmp(reply, "ng_th\r2a\n"));
        receiveLine("ng_at 00\r");
        receiveLine("ng_dc 08\r");
        receiveLine("ng_on 01\r");
        assert(currentPreset.paramData.switches.gate == 1 && !std::strcmp(reply,"ng_on\r01\n"));
    } else if (pass == 245) {
        assert(SharcTask->setParameter(DSP_ADDRESS_CAB, IR_VOLUME1_POS, 82) == Result::Queued);
        assert(SharcTask->setParameter(DSP_ADDRESS_CAB, IR_PAN1_POS, 0) == Result::Queued);
        assert(SharcTask->setParameter(DSP_ADDRESS_MODULES_ENABLE, ENABLE_CAB, 1) == Result::Queued);
        assert(SharcTask->setParameter(DSP_ADDRESS_CAB, IR_VOLUME1_POS, 128) == Result::OutOfRange);
    } else if (pass == 249) {
        throw Finished{};
    }
}

void testAccessors()
{
    static TSharcTask task;
    SharcTask = &task;
    sys_para[System::MASTER_VOLUME] = 17;
    master_volume_init();
    console.Init(1, 256);
    console.RecvChar(receiveChar);
    console.SetTakeSem([]{});
    console.SetGiveSem([]{});
    static uint32_t indexed;
    console.AddAccessorHandler("indexed", [](uint32_t arg) { indexed = arg; });
    receiveLine("indexed ffff 1234\r");
    assert(indexed == 0xffff1234u);
    set_master_handlers(&console);
    set_gate_handlers(&console);
    assert(task.setParameter(WIRE_MASTER, WIRE_LEVEL, uint8_t(7)) == TSharcTask::Result::NotReady);
    try { static_cast<TTask&>(task).Code(); }
    catch (Finished&) { std::puts("Accessors, Console parser, queue and SHARC PASS"); }
}
