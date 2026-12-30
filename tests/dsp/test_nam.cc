#include "control_mock/platform.h"
#include "storage/nam_library.h"
#include "storage/directory_entries.h"
#include "parameters.h"
#include "frame.h"
#include "ir_transfer.h"
#include "storage/ir_wav.h"
#include <fstream>
#include <iterator>
#include <cstdio>
extern "C" {
#include "control/transport.h"
#include "modules/nam/nam.h"
#include "modules/ir/ir.h"
#include "audio/audio.h"
void nam_pipeline_memory_init();
unsigned int test_hot_weight();
void cutNextFrame(int position);
}

using Nam::Result;
using Nam::Action;
static const char* names[] = {"z.Full.N2P1", "dir.bin", "zz.Raw.NaM", "A profile.bin", "hidden.bin"};
static unsigned entries;
static bool missing, failRead, changeMedia, failRescan;
static std::vector<uint8_t> images[5];
static std::string lastOpened;
FRESULT f_opendir(DIR* dir, const char* path)
{
    dir->index = 0;
    const std::string p(path);
    if (p == "0:/NAM") {
        dir->depth = 0;
        return missing ? FR_NO_PATH : FR_OK;
    }
    if (p == "0:/NAM/dir.bin") dir->depth = 1;
    else if (p == "0:/NAM/dir.bin/empty") dir->depth = 2;
    else if (p == "0:/NAM/dir.bin/nested") dir->depth = 3;
    else if (p == "0:/MANY") dir->depth = 4;
    else return FR_NO_PATH;
    return FR_OK;
}
FRESULT f_readdir(DIR* dir, FILINFO* info)
{
    char generated[16] = {};
    const char* name = nullptr;
    unsigned attr = 0;
    if (dir->depth == 0 && dir->index < entries) {
        const unsigned i = dir->index;
        name = names[i];
        attr = i == 1 ? AM_DIR : i == 4 ? AM_HID : 0;
    } else if (dir->depth == 1) {
        if (dir->index == 0) { name = "nested"; attr = AM_DIR; }
        if (dir->index == 1) { name = "empty"; attr = AM_DIR; }
        if (dir->index == 2) { name = "ignore.txt"; }
        if (dir->index == 3) { name = ".."; attr = AM_DIR; }
    } else if (dir->depth == 3 && dir->index == 0) {
        name = names[3];
    }
    if (dir->depth == 4) {
        if (dir->index < 70) {
            std::snprintf(generated,sizeof generated,"F%03u.WAV",70u-dir->index);
            name = generated;
        } else if (dir->index == 70) { name = ".."; attr = AM_DIR; }
        else if (dir->index == 71) { name = "Folder"; attr = AM_DIR; }
        else if (dir->index == 72) { name = "ignore.txt"; }
        else if (dir->index == 73) { name = "hidden.wav"; attr = AM_HID; }
    }
    if (!name) { info->fname[0] = 0; return FR_OK; }
    ++dir->index;
    info->fattrib = attr;
    std::strcpy(info->fname, "SHORT.BIN");
    std::strcpy(info->lfname, name);
    return FR_OK;
}
FRESULT f_closedir(DIR*) { return FR_OK; }
FRESULT f_open(FIL* f, const char* path, unsigned mode)
{
    assert(mode == FA_READ);
    lastOpened = path;
    if (lastOpened == "0:/NAM/dir.bin/nested/A profile.bin") {
        *f = {3, unsigned(images[3].size()), 0, 0};
        return FR_OK;
    }
    for (unsigned i = 0; i < entries; ++i) {
        if (std::string("0:/NAM/") + names[i] == path) {
            *f = {i, unsigned(images[i].size()), 0, 0};
            return FR_OK;
        }
    }
    return FR_DISK_ERR;
}
FRESULT f_close(FIL*) { return FR_OK; }
FRESULT f_lseek(FIL* f, unsigned pos) { f->pos = pos; ++f->pass; return FR_OK; }
FRESULT f_read(FIL* f, void* dest, unsigned size, UINT* count)
{
    // Third seek starts the second conversion of the selected array.
    if (failRescan && f->pass == 3 && f->pos > 15000) return FR_DISK_ERR;
    if (failRead && f->pass && f->pos > 1000) return FR_DISK_ERR;
    size = std::min(size, f->fsize - f->pos);
    ++ticks;
    if (size) std::memcpy(dest, images[f->file].data() + f->pos, size);
    if (changeMedia && f->pass && f->pos == NAM_CHUNK_BYTES)
        static_cast<uint8_t*>(dest)[0] ^= 1;
    *count = size;
    f->pos += size;
    return FR_OK;
}

static void audioBlock()
{
    int left[32] = {128000}, right[32] = {}, outL[32], outR[32];
    cp100fx_dsp_chain_process(left, right, outL, outR, 32);
}

struct Bus : Nam::Link {
    unsigned sent = 0, retried = 0;
    bool compare = false;
    bool corrupt = false, cut = false;
    Nam::Status transaction(const Nam::Request& r) override
    {
        ++sent;
        ++ticks;
        // Run both the idle foreground and independent audio block boundary.
        for (unsigned i = 0; i < 32; ++i) control_poll();
        audioBlock();
        if (r.parameter == NAM_DATA) {
            const unsigned index = DspFrame::readU16LE(r.body + NAM_INDEX_OFFSET);
            if (compare) {
                unsigned start = index * NAM_CHUNK_BYTES;
                unsigned n = std::min(unsigned(NAM_CHUNK_BYTES), NAM_IMAGE_BYTES - start);
                assert(!std::memcmp(r.body + NAM_PAYLOAD_OFFSET, images[3].data() + start, n));
            }
            if (index == 5 && corrupt) {
                corrupt = false;
                Nam::Request altered = r;
                altered.body[NAM_PAYLOAD_OFFSET] ^= 1;
                auto status = Nam::exchange(altered);
                assert(status.valid && status.next == index);
                ++retried;
                return status;
            }
            if (index == 11 && cut) {
                cut = false;
                cutNextFrame(55);
            }
            if (index == 22) {
                assert(DspControl::writeParameter({WIRE_MASTER, WIRE_LEVEL, DspControl::Width::U8, 63}));
                assert(cp100fx_get_master_volume() == 63);
            }
        }
        auto status = Nam::exchange(r);
        if (r.parameter == NAM_DATA && status.valid && status.next == NAM_CHUNKS) {
            for (unsigned i = NAM_IMAGE_BYTES % NAM_CHUNK_BYTES; i < NAM_CHUNK_BYTES; ++i)
                assert(r.body[NAM_PAYLOAD_OFFSET + i] == 0);
        }
        return status;
    }
};

static std::vector<uint8_t> readImage(const char* file)
{
    std::ifstream in(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

void testNam()
{
    {
        using namespace DirectoryEntries;
        char selected[_MAX_LFN+1] = {};
        bool folder = false;
        Position p{};
        auto step = [&](Step s) {
            assert(select("0:/MANY",true,[](const char* n){return extension(n,"wav");},
                          [](){return true;},s,selected,folder,p)==FR_OK);
        };
        step(Step::Open);
        assert(folder && !std::strcmp(selected,"..") && p.total==70 && p.index==0);
        step(Step::Next);
        assert(folder && !std::strcmp(selected,"Folder") && p.index==0);
        for (unsigned i=1;i<=70;++i) {
            step(Step::Next);
            assert(!folder && p.index==i && p.total==70);
        }
        step(Step::Next);
        assert(p.index==70 && !std::strcmp(selected,"F070.WAV"));
        step(Step::Previous);
        assert(p.index==69);
        std::puts("Filtered directory cursor >64 files, order and counts PASS");
    }
    cp100fx_audio_init();
    nam_pipeline_memory_init();
    cp100fx_dsp_chain_init();
    auto* nam = static_cast<cp100fx_nam_context_t*>(cp100fx_dsp_context(CP100FX_DSP_MODULE_NAM));
    assert(nam);
    control_start();
    Nam::Library library;
    Bus link;
    auto run = [&](Action action) { library.perform(action, link); return library.view().state; };
    assert(run(Action::Open) == Result::NoCard);
    library.mounted();
    missing = true;
    assert(run(Action::Open) == Result::NoDirectory);
    missing = false;
    assert(run(Action::Open) == Result::Empty);
    entries = 5;
    assert(run(Action::Open) == Result::Selected);
    assert(library.view().folder && !std::strcmp(library.view().name, names[1]));
    assert(run(Action::Previous) == Result::Selected && library.view().folder);
    assert(run(Action::Load) == Result::Selected && !std::strcmp(library.view().name, ".."));
    assert(!std::strcmp(library.view().directory, "0:/NAM/dir.bin"));
    assert(run(Action::Next) == Result::Selected && !std::strcmp(library.view().name, "empty"));
    assert(run(Action::Load) == Result::Selected && !std::strcmp(library.view().name, ".."));
    assert(run(Action::Next) == Result::Selected && !std::strcmp(library.view().name, ".."));
    assert(run(Action::Load) == Result::Selected && !std::strcmp(library.view().name, "empty"));
    assert(run(Action::Next) == Result::Selected && !std::strcmp(library.view().name, "nested"));
    assert(run(Action::Load) == Result::Selected && !std::strcmp(library.view().name, ".."));
    assert(run(Action::Next) == Result::Selected && !library.view().folder);
    assert(run(Action::Load) == Result::Invalid && !link.sent);
    assert(lastOpened == "0:/NAM/dir.bin/nested/A profile.bin");
    assert(run(Action::Previous) == Result::Selected && library.view().folder);
    assert(run(Action::Load) == Result::Selected && !std::strcmp(library.view().name, "nested"));
    assert(run(Action::Previous) == Result::Selected);
    assert(run(Action::Previous) == Result::Selected && !std::strcmp(library.view().name, ".."));
    assert(run(Action::Load) == Result::Selected && !std::strcmp(library.view().name, names[1]));
    assert(run(Action::Next) == Result::Selected);
    assert(!std::strcmp(library.view().name, names[3]));
    assert(library.view().fileIndex == 1 && library.view().fileCount == 3);
    assert(run(Action::Next) == Result::Selected && !std::strcmp(library.view().name, names[0]));
    assert(library.view().fileIndex == 2 && library.view().fileCount == 3);
    assert(run(Action::Previous) == Result::Selected && !std::strcmp(library.view().name, names[3]));
    assert(!link.sent && run(Action::Load) == Result::Invalid && !link.sent);
    images[3] = readImage(std::getenv("NAM_FIRST"));
    images[0] = readImage(std::getenv("NAM_SECOND"));
    assert(images[3].size() == NAM_IMAGE_BYTES && images[0].size() == NAM_IMAGE_BYTES);
    images[3].back() ^= 1;
    assert(run(Action::Load) == Result::Invalid && !link.sent);
    images[3].back() ^= 1;
    link.corrupt = true;
    assert(run(Action::Load) == Result::Playing && link.retried == 1);
    const auto oldCrc = nam->crc;
    const auto oldWeight = test_hot_weight();
    assert(oldCrc == DspFrame::readU32LE(images[3].data() + 24));
    assert(nam->state == CP100FX_NAM_ACTIVE);
    // Scalar enable uses the real paired transport and existing NAM lifecycle.
    assert(DspControl::writeParameter({WIRE_NAM,NAM_ENABLE,DspControl::Width::U16,0}));
    for (unsigned i=0;i<CP100FX_NAM_FADE_BLOCKS;++i) audioBlock();
    assert(nam->state == CP100FX_NAM_OFF);
    const auto stopped = nam->blocks;
    audioBlock();
    assert(nam->blocks == stopped);
    assert(DspControl::writeParameter({WIRE_NAM,NAM_ENABLE,DspControl::Width::U16,1}));
    audioBlock();
    assert(nam->state == CP100FX_NAM_WARMING);
    for (unsigned i=1;i<CP100FX_NAM_WARM_BLOCKS+CP100FX_NAM_FADE_BLOCKS;++i) audioBlock();
    assert(nam->state == CP100FX_NAM_ACTIVE);
    assert(nam->crc == oldCrc && test_hot_weight() == oldWeight);
    assert(run(Action::Next) == Result::Selected);
    failRead = true;
    assert(run(Action::Load) == Result::FileError);
    failRead = false;
    link.cut = true;
    assert(run(Action::Load) == Result::LinkError);
    changeMedia = true;
    assert(run(Action::Load) == Result::Invalid);
    changeMedia = false;
    auto good = images[0];
    images[0] = readImage(std::getenv("NAM_UNSAFE"));
    assert(run(Action::Load) == Result::Invalid);
    images[0] = good;
    assert(nam->state == CP100FX_NAM_ACTIVE);
    assert(nam->crc == oldCrc && test_hot_weight() == oldWeight);
    assert(run(Action::Load) == Result::Playing);
    assert(nam->crc != oldCrc && test_hot_weight() != oldWeight);
    assert(cp100fx_get_master_volume() == 63);
    assert(nam->state == CP100FX_NAM_ACTIVE);
    assert(!library.view().json);
    images[2] = readImage(std::getenv("NAM_LITE"));
    assert(run(Action::Next) == Result::Selected && library.view().json);
    assert(library.view().unsupported && library.view().profile == Nam::ProfileKind::Light);
    const auto previous = nam->crc;
    const auto sent = link.sent;
    images[2] = readImage(std::getenv("NAM_LITE"));
    assert(run(Action::Load) == Result::NoFull && link.sent == sent);
    images[2].resize(64);
    assert(run(Action::Load) == Result::InvalidJson && link.sent == sent);
    images[2] = readImage(std::getenv("NAM_JSON"));
    failRead = true;
    assert(run(Action::Load) == Result::FileError && link.sent == sent);
    failRead = false;
    failRescan = true;
    assert(run(Action::Load) == Result::FileError && link.sent > sent);
    failRescan = false;
    assert(previous == nam->crc && nam->state == CP100FX_NAM_ACTIVE);
    link.compare = true;
    for (auto path : {"NAM_JSON", "NAM_CONTAINER"}) {
        images[2] = readImage(std::getenv(path));
        ticks = UINT32_MAX - 100;
        assert(run(Action::Load) == Result::Playing);
        assert(oldCrc == nam->crc && oldWeight == test_hot_weight());
    }
    std::puts("WaveNet and SlimmableContainer match every N2P1 byte, PASS");
    // Same physical frame transport, with a separate IR object and live NAM.
    struct IrBus : DspControl::BulkLink {
        unsigned writes = 0;
        unsigned reads = 0;
        DspControl::BulkStatus transaction(const DspControl::BulkRequest& r) override {
            if (r.parameter == IR_STATUS) ++reads;
            else ++writes;
            for (unsigned i=0;i<32;++i) control_poll();
            audioBlock();
            return DspControl::exchangeBulk(r);
        }
    } irBus;
    std::vector<uint8_t> wav(48,0);
    std::memcpy(wav.data(),"RIFF",4);
    DspFrame::writeU32LE(wav.data()+4,40);
    std::memcpy(wav.data()+8,"WAVEfmt ",8);
    DspFrame::writeU32LE(wav.data()+16,16);
    DspFrame::writeU16LE(wav.data()+20,1);
    DspFrame::writeU16LE(wav.data()+22,1);
    DspFrame::writeU32LE(wav.data()+24,48000);
    DspFrame::writeU32LE(wav.data()+28,144000);
    DspFrame::writeU16LE(wav.data()+32,3);
    DspFrame::writeU16LE(wav.data()+34,24);
    std::memcpy(wav.data()+36,"data",4);
    DspFrame::writeU32LE(wav.data()+40,3);
    wav[46]=0x40; // +0.5
    images[1]=wav;
    FIL irFile={1,unsigned(wav.size()),0,0};
    std::vector<uint8_t> pcm(IR_IMAGE_BYTES,0xff);
    DspFrame::writeU32LE(images[1].data()+24,44100);
    DspFrame::writeU32LE(images[1].data()+28,132300);
    assert(!Ir::readWav(irFile,pcm.data()));
    for (auto byte : pcm) assert(byte == 0xff);
    DspFrame::writeU32LE(images[1].data()+24,96000);
    DspFrame::writeU32LE(images[1].data()+28,288000);
    assert(!Ir::readWav(irFile,pcm.data()));
    for (auto byte : pcm) assert(byte == 0xff);
    images[1] = wav;
    assert(Ir::readWav(irFile,pcm.data()));
    assert(pcm[2]==0x40 && pcm[3]==0 && pcm.back()==0);
    assert(Ir::upload(pcm.data(),pcm.size(),irBus,77)==Ir::Result::Playing);
    const unsigned uploaded = irBus.writes, polled = irBus.reads;
    assert(Ir::upload(pcm.data(),pcm.size(),irBus,78,true)==Ir::Result::Playing);
    assert(irBus.writes == uploaded && irBus.reads == polled + 1);
    // A different file cannot reuse the previous CRC-confirmed image.
    pcm[2] ^= 1;
    assert(Ir::upload(pcm.data(),pcm.size(),irBus,79,true)==Ir::Result::Playing);
    assert(irBus.writes > uploaded);
    assert(nam->state==CP100FX_NAM_ACTIVE);
    assert(DspControl::writeParameter({WIRE_IR,IR_PAN,DspControl::Width::U16,0}));
    assert(DspControl::writeParameter({WIRE_IR,IR_ENABLE,DspControl::Width::U16,0}));
    for(unsigned i=0;i<8;++i) audioBlock();
    std::puts("PCM24 WAV and live NAM + IR transfer PASS");
    // Re-enter a nested directory and load its valid image by absolute path.
    for (unsigned i = 0; i < 3; ++i) assert(run(Action::Previous) == Result::Selected);
    assert(library.view().folder && !std::strcmp(library.view().name, names[1]));
    assert(run(Action::Load) == Result::Selected);
    assert(run(Action::Next) == Result::Selected);
    assert(run(Action::Next) == Result::Selected);
    assert(run(Action::Load) == Result::Selected);
    assert(run(Action::Next) == Result::Selected && !library.view().folder);
    link.compare = false;
    assert(run(Action::Load) == Result::Playing);
    assert(lastOpened == "0:/NAM/dir.bin/nested/A profile.bin");
    library.unmount();
    assert(library.view().state == Result::NoCard);
    library.mounted();
    assert(run(Action::Open) == Result::Selected && !std::strcmp(library.view().directory, "0:/NAM"));
    std::puts("SD catalog, N2P1, CRC retry, cut CS, bad addresses, two live activations and MASTER PASS");
}
