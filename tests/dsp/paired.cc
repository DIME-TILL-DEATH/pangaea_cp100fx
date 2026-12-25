// Compile the actual MCU master and DSP parser together. Only the electrical
// link/DMA and the source of the ISR statistics are simulated.
#include <cassert>
#include <cstdio>
#include "master.h"
#include "service.h"
#include "bus.h"
extern "C" {
#include "control/transport.h"
#include "board/spi_port.h"
#include "audio/audio.h"
#include "audio/audio_perf.h"
#include "audio/meters.h"
}

static unsigned ticks, count, position, starts, ends;
static volatile unsigned *dma;
static bool tx, selected, rising, grant, overflow, busy, ready = true;
static int failAt = -1;
static bool suppressReturn, suppressGrant;
static cp100fx_audio_perf_t perf;

extern "C" int cp100fx_audio_perf_snapshot(cp100fx_audio_perf_t *out)
{
    if (busy) return 0;
    *out = perf;
    return 1;
}

extern "C" void port_init() {}
extern "C" unsigned port_cycles() { return ticks; }
extern "C" int port_selected() { return selected; }
extern "C" int port_released() { bool seen = rising; rising = false; return seen; }
extern "C" void port_stop() { count = position = 0; dma = nullptr; }
extern "C" void port_arm(volatile unsigned *p, unsigned n, int transmit)
{
    dma = p;
    count = n;
    tx = transmit;
    overflow = false;
    position = 0;
}
extern "C" int port_complete(int transmit)
{
    return count && position == count && !overflow && tx == bool(transmit);
}
extern "C" int port_tx_primed() { return ready; }
extern "C" void port_signal(int high) { grant = high; }

namespace DspBus {
bool begin()
{
    assert(!selected && !grant);
    ++starts;
    selected = true;
    control_poll();
    return true;
}
bool exchange(uint8_t send, uint8_t& receive)
{
    if (failAt == 0) { failAt = -1; return false; }
    if (failAt > 0) --failAt;
    if (position == count) { overflow = true; return false; }
    if (tx) { assert(send == 0xff); receive = uint8_t(dma[position]); }
    else dma[position] = send;
    ++position;
    return true;
}
bool waitSignal(bool high)
{
    control_poll();
    return grant == high && !(high ? suppressGrant : suppressReturn);
}
bool release()
{
    selected = false;
    rising = true;
    return true;
}
void end() { ++ends; assert(!grant && !selected && count == 2 && !tx); }
}

static void byte(uint8_t value)
{
    uint8_t dummy;
    assert(DspBus::exchange(value, dummy));
}
static void release()
{
    DspBus::release();
    control_poll();
    DspBus::end();
}

int main()
{
    cp100fx_audio_init();
    cp100fx_set_master_volume(32);
    perf.budget_cycles = 262144;
    perf.windows = 42;
    perf.blocks = 0xfedcba98u;
    perf.max_handler_cycles = 230444;
    perf.mode1_failures = 0xaabbccddu;
    control_start();
    using namespace DspMaster;
    assert(probe());
    uint32_t budget = 123;
    assert(readBudget(budget) && budget == 262144);
    Performance v;
    assert(readLoad(v) && v.blocks == perf.blocks && v.windows == 42 && v.peak == 230444);
    uint32_t faults[8];
    assert(readFaults(faults) && faults[7] == perf.mode1_failures);
    assert(setVolume(100, 64));
    assert(setControl(WIRE_LEVEL, 110));
    uint8_t a,b;
    assert(readVolume(a,b) && a == 110 && b == 64);
    assert(!setVolume(0,128) && !setControl(WIRE_PARAMS,42));
    // Cut CS at each octet, including the two header octets.
    for (int i=0; i<4; ++i) {
        failAt = i;
        assert(!setVolume(1,2));
        assert(readVolume(a,b) && a==110 && b==64);
    }
    for (int i=0; i<34; ++i) {
        failAt = i;
        v.blocks = 17;
        assert(!readLoad(v) && v.blocks==17);
        assert(probe());
    }
    DspBus::begin(); byte(WIRE_MASTER); byte(WIRE_PARAMS);
    assert(DspBus::waitSignal(true));
    byte(3); byte(4); control_poll();
    assert(cp100fx_get_master_volume()==110); // complete but still selected
    overflow = true;
    release();
    assert(cp100fx_get_master_volume()==110);
    DspBus::begin(); byte(WIRE_MASTER); byte(WIRE_PARAMS);
    assert(DspBus::waitSignal(true));
    byte(1); byte(255); release();
    assert(readVolume(a,b) && a==110 && b==64);
    DspBus::begin(); byte(WIRE_SYSTEM); byte(WIRE_BUDGET);
    assert(!DspBus::waitSignal(true)); release();
    DspBus::begin(); byte(0xff); byte(0xff);
    assert(!DspBus::waitSignal(true)); release();
    ticks = 0xfff00000u;
    DspBus::begin(); byte(WIRE_MASTER); byte(WIRE_LEVEL);
    assert(DspBus::waitSignal(true)); byte(0);
    ticks += 4000001u; control_poll(); release();
    assert(control_stats.timeouts == 1 && cp100fx_get_master_volume()==110);
    // CS went high and low while the DSP was busy with audio.
    DspBus::begin(); byte(WIRE_MASTER); byte(WIRE_LEVEL);
    assert(DspBus::waitSignal(true)); byte(0);
    rising = true; control_poll(); release();
    assert(cp100fx_get_master_volume()==110);
    ready=false; assert(!probe()); ready=true;
    busy=true; assert(!readLoad(v)); busy=false;
    suppressGrant=true; assert(!setControl(WIRE_LEVEL, 77)); suppressGrant=false;
    suppressReturn=true; budget=123;
    assert(!readBudget(budget) && budget==123); suppressReturn=false;
    assert(probe());
    Levels levels;
    assert(!readLevels(TAP_COUNT, levels));
    assert(readLevels(TAP_INPUT, levels) && !levels.flags);
    const int il[]={-8388608,0},ir[]={0,65536},ol[]={0,-32768},orr[]={8388607,0};
    for (unsigned i=0;i<64;i++) meters_process(il,ir,ol,orr,2);
    assert(readLevels(TAP_INPUT, levels) && levels.epoch==1 &&
        levels.left==65535 && levels.right==512 && levels.flags==(TAP_VALID|TAP_CLIP_L));
    assert(readLevels(TAP_OUTPUT, levels) && levels.epoch==1 &&
        levels.left==256 && levels.right==65535 && levels.flags==(TAP_VALID|TAP_CLIP_R));
    for (uint8_t tap=TAP_PREAMP;tap<TAP_COUNT;tap++)
        assert(readLevels(tap, levels) && !levels.flags && !levels.left && !levels.right);

    using namespace DspControl;
    unsigned now = 0xfffffff0u;
    assert(!service(false,now,TAP_INPUT,levels));
    for(int i=0;i<4;i++) assert(!service(true,now++,TAP_INPUT,levels));
    assert(diagnostics.online && diagnostics.budget==262144 && diagnostics.peak==230444);
    assert(service(true,now++,TAP_INPUT,levels));
    requestMaster(3); requestMaster(7); requestExpression(43);
    assert(!service(true,now++,TAP_INPUT,levels));
    assert(readVolume(a,b) && a==7 && b==43);
    assert(!service(true,now+60,TAP_INPUT,levels)); // same window, no redraw
    assert(service(true,now+61,TAP_OUTPUT,levels));
    requestMaster(9);
    failAt=1;
    service(true,now,TAP_INPUT,levels);
    assert(!diagnostics.online && diagnostics.errors==1);
    unsigned before=starts;
    service(true,now+49,TAP_INPUT,levels);
    assert(starts==before);
    for(int i=0;i<5;i++) service(true,now+50+i,TAP_INPUT,levels);
    assert(diagnostics.online && cp100fx_get_master_volume()==9);
    assert(starts==ends);
    std::printf("Paired transport PASS (%u selections)\n",starts);
}
