#ifdef __MONO_MOD__
#include "nam_library.h"
#include <initializer_list>

namespace Nam {
static const char directory[] = "0:/NAM";
static const char prefix[] = "0:/NAM/";

static bool isProfile(const char* name)
{
    const char* extension = nullptr;
    for (const char* c = name; *c; ++c)
        if (*c == '.') extension = c + 1;
    if (!extension || extension == name + 1) return false;
    for (const char* suffix : {"bin", "n2p1"}) {
        const char* c = extension;
        while (*suffix && (*c == *suffix || (*c >= 'A' && *c <= 'Z' && *c + ('a' - 'A') == *suffix))) {
            ++c;
            ++suffix;
        }
        if (!*c && !*suffix) return true;
    }
    return false;
}

View Library::view() const
{
    taskENTER_CRITICAL();
    const View snapshot = display;
    taskEXIT_CRITICAL();
    return snapshot;
}

void Library::publish(Result result)
{
    View next = {};
    next.state = result;
    for (unsigned i = 0; i + 1 < sizeof next.name && selected[i]; ++i) next.name[i] = selected[i];
    taskENTER_CRITICAL();
    display = next;
    taskEXIT_CRITICAL();
}

void Library::progress(Result result, unsigned percent)
{
    taskENTER_CRITICAL();
    display.state = result;
    display.percent = percent;
    taskEXIT_CRITICAL();
}

void Library::unmount()
{
    cancelRead();
    selected[0] = 0;
    publish(Result::NoCard);
}

Result Library::browse(Action action)
{
    // One directory pass per step, constant memory. Never change the IR working directory.
    DIR dir;
    FRESULT result = f_opendir(&dir, directory);
    if (result != FR_OK) {
        selected[0] = 0;
        return result == FR_NO_PATH ? Result::NoDirectory : Result::FileError;
    }
    FILINFO info = {};
    char longName[_MAX_LFN + 1] = {};
    char candidate[_MAX_LFN + 1] = {};
    info.lfname = longName;
    info.lfsize = sizeof longName;
    bool found = false;
    const bool backwards = action == Action::Previous;
    while (cardPresent() && (result = f_readdir(&dir, &info)) == FR_OK && info.fname[0]) {
        if (info.fattrib & (AM_DIR | AM_HID | AM_SYS)) continue;
        const char* name = *longName ? longName : info.fname;
        if (!isProfile(name)) continue;
        int order = kgp_sdk_libc::strcmp(name, selected);
        if (!order) found = true;
        if (action == Action::Open && found) break;
        if (action != Action::Open && selected[0] && (backwards ? order >= 0 : order <= 0))
            continue;
        int rank = kgp_sdk_libc::strcmp(name, candidate);
        if (!candidate[0] || (backwards ? rank > 0 : rank < 0))
            kgp_sdk_libc::strcpy(candidate, name);
    }
    if (f_closedir(&dir) != FR_OK || result != FR_OK) return Result::FileError;
    if (candidate[0] && !(action == Action::Open && found))
        kgp_sdk_libc::strcpy(selected, candidate);
    else if (!found)
        selected[0] = 0;
    return selected[0] ? Result::Selected : Result::Empty;
}

class CardFile : public Source {
    FIL file;
    Library& owner;
public:
    explicit CardFile(Library& library) : owner(library) {}
    bool open(const char* path) { return f_open(&file, path, FA_READ) == FR_OK; }
    void close() { f_close(&file); }
    uint32_t size() const override { return f_size(&file); }
    bool read(uint8_t* dest, unsigned size) override
    {
        UINT count = 0;
        return owner.cardPresent() && f_read(&file, dest, size, &count) == FR_OK &&
               count == size && owner.cardPresent();
    }
    bool rewind() override { return f_lseek(&file, 0) == FR_OK; }
    void progress(Result state, unsigned percent) override { owner.progress(state, percent); }
};

Result Library::load(Link& link)
{
    char path[sizeof prefix + _MAX_LFN];
    kgp_sdk_libc::strcpy(path, prefix);
    kgp_sdk_libc::strcpy(path + sizeof prefix - 1, selected);
    CardFile file(*this);
    if (!file.open(path)) return Result::FileError;
    if (++generation == 0) ++generation;
    const Result result = upload(file, link, generation);
    file.close();
    return result;
}

void Library::perform(Action action, Link& link)
{
    if (!cardPresent()) { unmount(); return; }
    if (action == Action::Load && selected[0]) publish(load(link));
    else publish(browse(action == Action::Load ? Action::Open : action));
}
}
#endif
