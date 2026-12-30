// Compile the actual MCU master and DSP parser together. Only the electrical
// link/DMA and the source of the ISR statistics are simulated.
#include <cassert>
#include <cstdio>
#include "frame.h"
#include "session.h"
#include "bus.h"
#include "codec.h"
#include <vector>
extern "C" {
#include "control/transport.h"
#include "board/spi_port.h"
#include "audio/audio.h"
#include "audio/audio_perf.h"
#include "audio/meters.h"
#include "dsp/dsp_chain.h"
#include "modules/gate/gate.h"
}

TickType_t ticks;
static unsigned count, position, starts, ends;
static volatile unsigned *dma;
static bool tx, selected, rising, grant, overflow, busy, ready = true;
static int failAt = -1;
extern "C" void cutNextFrame(int positionToCut) { failAt = positionToCut; }
static bool suppressReturn, suppressGrant;
static cp100fx_audio_perf_t perf;
GPIO_TypeDef port;
static bool pdn, codecCs;
#ifdef __DEV_BOARD__
constexpr unsigned resetPin = GPIO_Pin_8;
#else
constexpr unsigned resetPin = GPIO_Pin_10;
#endif
static std::vector<uint16_t> writes;
static std::vector<uint16_t> headers;
void GPIO_SetBits(GPIO_TypeDef*, uint16_t pin) { (pin == resetPin ? pdn : codecCs) = true; }
void GPIO_ResetBits(GPIO_TypeDef*, uint16_t pin) { (pin == resetPin ? pdn : codecCs) = false; }
void HW_Delay(uint64_t) {}
void SPI_I2S_SendData(int, uint16_t word)
{
    assert(pdn && !codecCs && !selected && !grant);
    writes.push_back(word);
}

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
    if (high && position == 2 && !tx) headers.push_back((dma[0] << 8) | dma[1]);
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

int main(int argc, char **)
{
    cp100fx_audio_init();
    cp100fx_set_master_volume(32);
    perf.sequence = 0x11223344;
    perf.avg_256_cycles = 100123;
    perf.window_max_cycles = 219333;
    perf.last_handler_cycles = 185987;
    perf.handler_over_budget = 1;
    perf.over_budget = 2;
    perf.late_entry = 3;
    perf.repeated_half = 4;
    perf.rx_reused = 5;
    perf.tx_active_after_pack = 6;
    perf.budget_cycles = 262144;
    perf.windows = 42;
    perf.blocks = 0xfedcba98u;
    perf.max_handler_cycles = 230444;
    perf.mode1_failures = 0xaabbccddu;
    control_start();
    using namespace DspControl;
    uint8_t bytes[2];
    DspFrame::writeU16LE(bytes, 0x1234);
    assert(bytes[0] == 0x34 && bytes[1] == 0x12);
    assert(validate({WIRE_MASTER, WIRE_LEVEL, Width::U16, 1}) == SubmitResult::WrongType);
    assert(validate({WIRE_MASTER, WIRE_LEVEL, Width::U8, 128}) == SubmitResult::OutOfRange);
    assert(!writeParameter({WIRE_MASTER, WIRE_PARAMS, Width::U16, 0x1234}));
    assert(!writeParameter({WIRE_SYSTEM, WIRE_INFO, Width::U8, 1}));
    assert(!writeParameter({WIRE_NAM, 0x7f, Width::U8, 1}));
    assert(probe());
    MemoryReport memory{};
    assert(readMemory(memory) && memory.status == CP100FX_SDRAM_OFF);
    assert(!memory.testedWords && !memory.availableWords && !memory.fullPass());
    uint32_t budget = 123;
    assert(readBudget(budget) && budget == 262144);
    Performance v;
    assert(readLoad(v) && v.blocks == perf.blocks && v.windows == 42 && v.peak == 230444);
    assert(v.sequence == perf.sequence && v.budget == perf.budget_cycles);
    assert(v.average == perf.avg_256_cycles && v.windowPeak == perf.window_max_cycles);
    assert(v.last == perf.last_handler_cycles);
    Faults faults;
    assert(readFaults(faults) && faults.mode1Failures == perf.mode1_failures);
    assert(faults.sequence == perf.sequence && faults.handlerOverBudget == 1);
    assert(faults.overBudget == 2 && faults.lateEntry == 3 && faults.repeatedHalf == 4);
    assert(faults.rxReused == 5 && faults.txActiveAfterPack == 6);
    assert(setVolume({100, 64}));
    assert(writeParameter({WIRE_MASTER, WIRE_LEVEL, Width::U8, 110}));
    MasterSettings volume;
    assert(readVolume(volume) && volume.level == 110 && volume.expression == 64);
    assert(!setVolume({0,128}) && !writeParameter({WIRE_MASTER, WIRE_PARAMS, Width::U8, 42}));
    // Cut CS at each octet, including the two header octets.
    for (int i=0; i<4; ++i) {
        failAt = i;
        assert(!setVolume({1,2}));
        assert(readVolume(volume) && volume.level==110 && volume.expression==64);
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
    assert(readVolume(volume) && volume.level==110 && volume.expression==64);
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
    suppressGrant=true; assert(!writeParameter({WIRE_MASTER, WIRE_LEVEL, Width::U8, 77})); suppressGrant=false;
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

    Session session;
    CODEC_Init();
    cp100fx_audio_init();
    control_start();
    headers.clear();
    const bool dspFirst = argc > 1;
    auto step = [&](bool pinReady, uint8_t tap) {
        const bool update = session.service(pinReady, ticks, tap, levels);
        ++ticks;
        return update;
    };
    auto run = [&](bool pinReady, unsigned n) {
        unsigned updates = 0;
        while (n--) updates += step(pinReady, TAP_INPUT);
        return updates;
    };
    // MCU first. Neither a missing DSP nor a glitch may release PDN.
    if (!dspFirst) {
        run(false,5000);
        run(true,4);
        run(false,1);
    }
    assert(!pdn && writes.empty() && headers.empty());
    ticks = UINT32_MAX-12;
    run(true,10);
    assert((headers == std::vector<uint16_t>{0x8000,0x017f}));
    assert(!pdn && writes.empty() && cp100fx_get_master_volume()==127 && cp100fx_get_expression_volume()==127);
    assert(run(true,160)==1);
    assert((writes == std::vector<uint16_t>{0xa264,0xa103,0xa301}));
    assert(headers[2]==0x8011 && headers[3]==0x8012 && headers[4]==0x8013 && headers[5]==0x8021);
    assert(session.online && session.sessions==1 && session.telemetry.load.budget==262144);
    assert(session.telemetry.memoryStatus == CP100FX_SDRAM_OFF);
    assert(session.telemetry.load.peak==230444 && session.telemetry.faults.mode1Failures==perf.mode1_failures);
    run(true,1200);
    for (auto header : headers) assert(header != 0x817f);
    session.write({WIRE_MASTER, WIRE_LEVEL, Width::U8, 3}, ticks);
    session.write({WIRE_MASTER, WIRE_LEVEL, Width::U8, 77}, ticks);
    session.write({WIRE_MASTER, WIRE_EXPRESSION, Width::U8, 43}, ticks);
    assert(!step(true, TAP_INPUT));
    assert(readVolume(volume) && volume.level==77 && volume.expression==43);
    assert(!step(true, TAP_INPUT)); // same window, no redraw
    assert(step(true,TAP_OUTPUT));
    // Reload only the DSP. No MCU initialization or user input follows.
    run(false,1);
    assert(!pdn && !session.online);
    cp100fx_audio_init();
    control_start();
    headers.clear();
    run(false,50);
    assert(session.telemetry.memoryStatus == -1);
    assert(!pdn && headers.empty() && cp100fx_get_master_volume()==127);
    run(true,170);
    assert(pdn && session.online && session.sessions==2);
    assert(cp100fx_get_master_volume()==77 && cp100fx_get_expression_volume()==43);
    assert(writes.size()==6 && headers[0]==0x8000 && headers[1]==0x017f && headers[2]==0x8011);
    // Reset during codec startup. A new gain must be sent before release.
    run(false,1);
    run(true,70);
    assert(pdn && writes.size()==6);
    run(false,1);
    assert(!pdn);
    run(true,9);
    session.write({WIRE_MASTER, WIRE_LEVEL, Width::U8, 9}, ticks);
    run(true,5);
    assert(!pdn && cp100fx_get_master_volume()==9);
    run(true,170);
    assert(session.sessions==3 && writes.size()==9);
    // Lost grant despite a low idle pin. Recover even when no edge was sampled.
    failAt=1;
    session.write({WIRE_MASTER, WIRE_LEVEL, Width::U8, 12}, ticks);
    ++ticks;
    assert(!pdn && !session.online && session.errors==1);
    unsigned before=starts;
    run(true,49);
    assert(starts==before);
    run(true,185);
    assert(session.online && cp100fx_get_master_volume()==12);
    // Low READY with no valid INFO must keep PDN low.
    run(false,1);
    suppressGrant=true;
    run(true,150);
    assert(!pdn && !session.online);
    suppressGrant=false;
    run(false,1);
    CODEC_Mute();
    run(true,205);
    assert(pdn && session.online && writes[writes.size()-2]==0xa102);
    cp100fx_dsp_chain_init();
    const auto gateStart = headers.size();
    extern void testAccessors();
    testAccessors();
    unsigned gateFrames = 0;
    for (auto i = gateStart; i < headers.size(); ++i)
        if ((headers[i] >> 8) == WIRE_GATE)
            gateFrames |= 1u << (headers[i] & 255u);
    assert(gateFrames == 30u && cp100fx_gate.needs_process(cp100fx_dsp_context(CP100FX_DSP_MODULE_GATE)));
    int l[32], r[32], outL[32], outR[32];
    for (unsigned i=0;i<32;++i) l[i]=r[i]=1000;
    for (unsigned i=0;i<4;++i) cp100fx_dsp_chain_process(l,r,outL,outR,32);
    assert(outL[31]==0 && outR[31]==0);
    assert(writeParameter({WIRE_GATE,GATE_ENABLE,Width::U16,0}));
    for (unsigned i=0;i<4;++i) cp100fx_dsp_chain_process(l,r,outL,outR,32);
    assert(!cp100fx_gate.needs_process(cp100fx_dsp_context(CP100FX_DSP_MODULE_GATE)) && outL[31]>0 && outR[31]>0);
    extern void testNam();
    testNam();
    // Drive the foreground allocator and audio boundary as the board would.
    cp100fx_dsp_chain_init();
    session.selectType(1,TYPE_CHORUS,true,ticks);
    session.selectType(6,TYPE_CHORUS,true,ticks);
    auto serviceFx = [&]() {
        control_poll();
        cp100fx_dsp_chain_process(l,r,outL,outR,32);
        step(true,TAP_INPUT);
    };
    for (unsigned i=0;i<160;++i) serviceFx();
    assert(session.online);
    assert(cp100fx_dsp_bound_type(CP100FX_DSP_MODULE_FX1)==TYPE_CHORUS);
    assert(cp100fx_dsp_bound_type(CP100FX_DSP_MODULE_FX2)==TYPE_CHORUS);
    assert(cp100fx_dsp_context(CP100FX_DSP_MODULE_FX1)!=cp100fx_dsp_context(CP100FX_DSP_MODULE_FX2));
    session.selectType(1,TYPE_FLANGER,true,ticks);
    for (unsigned i=0;i<160;++i) serviceFx();
    assert(cp100fx_dsp_bound_type(CP100FX_DSP_MODULE_FX1)==TYPE_FLANGER);
    assert(cp100fx_dsp_bound_type(CP100FX_DSP_MODULE_FX2)==TYPE_CHORUS);
    session.selectType(1,TYPE_NONE,false,ticks);
    session.selectType(6,TYPE_NONE,false,ticks);
    for (unsigned i=0;i<160;++i) serviceFx();
    assert(cp100fx_dsp_bound_type(CP100FX_DSP_MODULE_FX1)==TYPE_NONE);
    assert(cp100fx_dsp_bound_type(CP100FX_DSP_MODULE_FX2)==TYPE_NONE);
    assert(starts==ends);
    std::printf("Paired transport and codec restart PASS (%s first, %u selections)\n",
        dspFirst ? "DSP" : "MCU", starts);
}
