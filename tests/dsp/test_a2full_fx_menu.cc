#include "a2full_fx_menu_mock.h"
#include "a2fullfxmenu.h"
#include <cstdio>

static Display display;
Display* DisplayTask = &display;
static Sharc sharc;
Sharc* SharcTask = &sharc;
uint32_t ticks = 0;
struct Model {
    uint16_t values[16][2]{};
    unsigned writes = 0, opens = 0;
    uint8_t lastSlot = 255;
    bool reject = false, available = true;
};
static bool get(void* p, uint8_t slot, uint8_t param, uint16_t& value)
{
    auto& m = *static_cast<Model*>(p);
    if (!m.available) return false;
    value = m.values[slot][param]; return true;
}
static bool set(void* p, uint8_t slot, uint8_t param, uint16_t value)
{
    auto& m = *static_cast<Model*>(p);
    ++m.writes; m.lastSlot = slot;
    if (m.reject) return false;
    m.values[slot][param] = value; return true;
}
static AbstractMenu* editor(void* p, AbstractMenu*, uint8_t slot)
{
    auto& m = *static_cast<Model*>(p);
    ++m.opens; m.lastSlot = slot; return new AbstractMenu;
}
int main()
{
    Model model;
    const A2FullFxMenu::Access access = {&model,get,set,editor,
        [](void*,uint16_t type) -> const char* {
            switch(type) {
            case TYPE_NONE: return "None";
            case TYPE_CHORUS: return "Chorus";
            case TYPE_FLANGER: return "Flanger";
            case TYPE_PHASER: return "Phaser";
            case TYPE_TREMOLO: return "Tremolo";
            case TYPE_RESONANCE_FILTER: return "Res.Filter";
            default: return nullptr;
            }
        }};
    const auto& config = Preset::configuration(Preset::Type::A2FULL);
    assert(Preset::configuration(Preset::Type::CLASSIC).prePost);
    assert(!Preset::configuration(Preset::Type::A2LIGHT).implemented);
    assert(!config.prePost && config.groupCount == 2);
    A2FullFxMenu pre(nullptr,config.groups[0],access), post(nullptr,config.groups[1],access);
    pre.show();
    assert(display.lines[0].find("Off") == 0 && display.lines[1].find("None") == 0);
    assert(display.lines[3] == "CPU: --%");
    pre.keyDown(); assert(!model.opens);
    pre.encoderPressed(); pre.encoderClockwise();
    assert(model.writes == 1 && model.values[0][1] == 1 && model.lastSlot == 0);
    pre.keyDown(); assert(model.opens == 1 && model.lastSlot == 0);
    pre.encoderPressed(); pre.encoderClockwise(); pre.keyDown(); assert(model.opens == 1);
    pre.encoderPressed();
    for (int i=0;i<5;++i) pre.encoderClockwise();
    assert(model.values[1][0] == 7 && model.writes == 6);
    pre.keyDown(); assert(model.opens == 2 && model.lastSlot == 1);
    post.show(); post.encoderClockwise(); post.encoderPressed();
    for (int i=0;i<6;++i) post.encoderClockwise();
    assert(model.values[6][0] == 6 && model.values[1][0] == 7);
    assert(model.writes == 10 && model.values[5][1] == 0);
    post.keyDown(); assert(model.opens == 3 && model.lastSlot == 6);
    model.reject = true; post.encoderCounterClockwise();
    assert(model.values[6][0] == 6 && display.lines[1].find("Tremolo") == 0);
    model.reject = false;
    model.values[6][0] = 3; post.refresh(); // external model change, not menu cache
    assert(display.lines[1].find("Chorus") == 0);
    model.values[6][0] = 7; post.refresh(); post.keyDown(); // forbidden stale type
    assert(display.lines[1].find("--") == 0 && model.opens == 3);
    model.available = false; post.refresh(); post.keyDown(); assert(model.opens == 3);
    sharc.cpu = 91; ticks = 799; post.task(); assert(display.lines[3] == "CPU: --%");
    ticks = 800; post.task(); assert(display.lines[3] == "CPU: 91%");
    sharc.cpu = 1000; ticks = 1600; post.task(); assert(display.lines[3] == "CPU: >999%");
    sharc.cpu = 7; ticks = 2400; post.task(); assert(display.lines[3] == "CPU: 7%");
    model.available = true;
    const Preset::FxGroup noEq = {Preset::NoSlot,SLOT_FX2,config.groups[1].types,config.groups[1].count};
    model.values[SLOT_FX2][0] = TYPE_CHORUS;
    A2FullFxMenu effectsOnly(nullptr,noEq,access);
    effectsOnly.show();
    assert(display.lines[0].find("Chorus") == 0);
    effectsOnly.keyDown();
    assert(model.lastSlot == SLOT_FX2);
    std::puts("A2FullFxMenu: two independent bindings, conditional editors, mono-only RF, CPU PASS");
}
