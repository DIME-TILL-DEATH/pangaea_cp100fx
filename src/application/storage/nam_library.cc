#ifdef __MONO_MOD__
#include "nam_library.h"
#include "../nam/full_image.h"

namespace Nam {
static const char directory[] = "0:/NAM";
static const char prefix[] = "0:/NAM/";

enum class Format { Unknown, Binary, Json };

static bool matches(const char* text, const char* lower)
{
    while (*text && *lower) {
        char c = *text++;
        if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
        if (c != *lower++) return false;
    }
    return !*text && !*lower;
}

static Format format(const char* name)
{
    const char* extension = nullptr;
    for (const char* c = name; *c; ++c)
        if (*c == '.') extension = c + 1;
    if (!extension || extension == name + 1) return Format::Unknown;
    if (matches(extension, "nam")) return Format::Json;
    if (matches(extension, "bin") || matches(extension, "n2p1")) return Format::Binary;
    return Format::Unknown;
}

View Library::view() const
{
    taskENTER_CRITICAL();
    const View snapshot = display;
    taskEXIT_CRITICAL();
    return snapshot;
}

void Library::publish(Result result, Timing timing)
{
    View next = {};
    next.state = result;
    next.timing = timing;
    next.json = format(selected) == Format::Json;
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
        if (format(name) == Format::Unknown) continue;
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

// Keep FatFs and the RTOS clock outside the parser and the SPI protocol.
class CardFile : public Json::Input {
    FIL file;
    Library& owner;
public:
    explicit CardFile(Library& library) : owner(library) {}
    bool open(const char* path) { return f_open(&file, path, FA_READ) == FR_OK; }
    void close() { f_close(&file); }
    uint32_t size() const { return f_size(&file); }
    int read(uint8_t* dest, unsigned size) override
    {
        UINT count = 0;
        if (!owner.cardPresent() || f_read(&file, dest, size, &count) != FR_OK ||
            !owner.cardPresent()) return -1;
        return int(count);
    }
    bool seek(uint32_t offset) override
    {
        return owner.cardPresent() && offset <= size() && f_lseek(&file, offset) == FR_OK;
    }
};

class CardImage : public BinarySource {
    CardFile& file;
public:
    explicit CardImage(CardFile& source) : file(source) {}
    uint32_t size() const override { return file.size(); }
    bool read(uint8_t* dest, unsigned n) override { return file.read(dest, n) == int(n); }
    bool rewind() override { return file.seek(0); }
};

class LoadProgress : public Progress {
    Library& library;
    Timing& times;
    TickType_t started = xTaskGetTickCount();

    uint32_t elapsed() const { return (xTaskGetTickCount() - started) * portTICK_PERIOD_MS; }
public:
    LoadProgress(Library& owner, Timing& timing) : library(owner), times(timing) {}
    void progress(Result state, unsigned percent) override
    {
        if (state == Result::Sending && percent == 0) times.prepareMs = elapsed();
        if (state == Result::Checking) times.sendMs = elapsed() - times.prepareMs;
        library.progress(state, percent);
    }
    void finish() { times.dspMs = elapsed() - times.prepareMs - times.sendMs; }
};

Result Library::load(Link& link, Timing& timing)
{
    LoadProgress observer(*this, timing);
    char path[sizeof prefix + _MAX_LFN];
    kgp_sdk_libc::strcpy(path, prefix);
    kgp_sdk_libc::strcpy(path + sizeof prefix - 1, selected);
    CardFile file(*this);
    if (!file.open(path)) return Result::FileError;
    if (++generation == 0) ++generation;
    Result result;
    if (format(selected) == Format::Json) {
        result = uploadFull(file, link, generation, observer);
    } else {
        CardImage image(file);
        result = upload(image, link, generation, observer);
    }
    if (result == Result::Playing) observer.finish();
    file.close();
    return result;
}

void Library::perform(Action action, Link& link)
{
    if (!cardPresent()) { unmount(); return; }
    if (action == Action::Load && selected[0]) {
        Timing timing = {};
        Result result = load(link, timing);
        publish(result, timing);
    }
    else publish(browse(action == Action::Load ? Action::Open : action));
}
}
#endif
