#ifdef __MONO_MOD__
#include "nam_library.h"
#include "../nam/full_image.h"

namespace Nam {
static const char root[] = "0:/NAM";

static bool parentEntry(const char* name)
{
    return name[0] == '.' && name[1] == '.' && !name[2];
}

// Match the IR browser: parent, directories, then files.
static int compare(const char* a, bool aFolder, const char* b, bool bFolder)
{
    if (parentEntry(a) != parentEntry(b)) return parentEntry(a) ? -1 : 1;
    if (aFolder != bFolder) return aFolder ? -1 : 1;
    return kgp_sdk_libc::strcmp(a, b);
}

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

void Library::publish(Result result)
{
    View next = {};
    next.state = result;
    next.json = !folder && format(selected) == Format::Json;
    next.folder = folder;
    next.revision = ++revision;

    for (unsigned i = 0; i + 1 < sizeof next.name && selected[i]; ++i)
        next.name[i] = selected[i];

    // Same collapsed directory display as the IR browser: slash depth + leaf.
    const char* leaf = directory;
    unsigned depth = 0;
    for (const char* p = directory; *p; ++p) {
        if (*p == '/') {
            leaf = p + 1;
            ++depth;
        }
    }

    unsigned i = 0;
    while (i < depth && i < sizeof next.directory - 1) next.directory[i++] = '/';
    while (*leaf && i < sizeof next.directory - 1) next.directory[i++] = *leaf++;
    if (*leaf || i < depth)
        for (unsigned j = sizeof next.directory - 4; j < sizeof next.directory - 1; ++j)
            next.directory[j] = '.';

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
    kgp_sdk_libc::strcpy(directory, root);
    selected[0] = 0;
    folder = false;
    publish(Result::NoCard);
}

Result Library::browse(Action action)
{
    // One directory pass per step, constant memory. Never change the IR working directory.
    DIR dir;
    FRESULT result = f_opendir(&dir, directory);
    if (result != FR_OK) {
        return result == FR_NO_PATH ? Result::NoDirectory : Result::FileError;
    }

    FILINFO info = {};
    char longName[_MAX_LFN + 1] = {};
    char candidate[_MAX_LFN + 1] = {};
    info.lfname = longName;
    info.lfsize = sizeof longName;
    bool found = false, candidateFolder = false;
    const bool backwards = action == Action::Previous;

    auto consider = [&](const char* name, bool isFolder) {
        const int order = compare(name, isFolder, selected, folder);
        if (!order) found = true;
        if (action == Action::Open && found) return;
        if (action != Action::Open && selected[0] && (backwards ? order >= 0 : order <= 0))
            return;

        const int rank = compare(name, isFolder, candidate, candidateFolder);
        if (!candidate[0] || (backwards ? rank > 0 : rank < 0)) {
            kgp_sdk_libc::strcpy(candidate, name);
            candidateFolder = isFolder;
        }
    };

    // FatFs may omit dot entries. Always provide a way out of empty subfolders.
    if (kgp_sdk_libc::strcmp(directory, root)) consider("..", true);
    while (cardPresent() && !(action == Action::Open && found)) {
        longName[0] = 0;
        result = f_readdir(&dir, &info);
        if (result != FR_OK || !info.fname[0]) break;
        if (info.fattrib & (AM_HID | AM_SYS)) continue;

        const char* name = *longName ? longName : info.fname;
        if ((name[0] == '.' && !name[1]) || parentEntry(name)) continue;
        const bool isFolder = (info.fattrib & AM_DIR) != 0;
        if (!isFolder && format(name) == Format::Unknown) continue;
        consider(name, isFolder);
    }

    const FRESULT closed = f_closedir(&dir);
    if (!cardPresent()) return Result::NoCard;
    if (closed != FR_OK || result != FR_OK) return Result::FileError;

    if (candidate[0] && !(action == Action::Open && found)) {
        kgp_sdk_libc::strcpy(selected, candidate);
        folder = candidateFolder;
    } else if (!found) {
        selected[0] = 0;
        folder = false;
    }

    return selected[0] ? Result::Selected : Result::Empty;
}

Result Library::enter()
{
    char previous[_MAX_LFN + 1];
    char previousSelection[_MAX_LFN + 1];
    kgp_sdk_libc::strcpy(previous, directory);
    kgp_sdk_libc::strcpy(previousSelection, selected);

    if (parentEntry(selected)) {
        if (!kgp_sdk_libc::strcmp(directory, root)) return Result::Selected;
        unsigned end = kgp_sdk_libc::strlen(directory);
        while (directory[end] != '/') --end;
        kgp_sdk_libc::strcpy(selected, directory + end + 1);
        directory[end] = 0;
    } else {
        const unsigned length = kgp_sdk_libc::strlen(directory);
        const unsigned nameLength = kgp_sdk_libc::strlen(selected);
        if (length + 1 + nameLength >= sizeof directory) return Result::FileError;
        directory[length] = '/';
        kgp_sdk_libc::strcpy(directory + length + 1, selected);
        selected[0] = 0;
    }

    const Result result = browse(Action::Open);
    if (result != Result::Selected && result != Result::Empty) {
        kgp_sdk_libc::strcpy(directory, previous);
        kgp_sdk_libc::strcpy(selected, previousSelection);
        folder = true;
    }

    return result;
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
public:
    explicit LoadProgress(Library& owner) : library(owner) {}
    void progress(Result state, unsigned percent) override
    {
        library.progress(state, percent);
    }
};

Result Library::load(Link& link)
{
    LoadProgress observer(*this);
    char path[sizeof directory + sizeof selected];
    kgp_sdk_libc::strcpy(path, directory);
    const unsigned length = kgp_sdk_libc::strlen(path);
    path[length] = '/';
    kgp_sdk_libc::strcpy(path + length + 1, selected);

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

    file.close();
    return result;
}

void Library::perform(Action action, Link& link)
{
    if (!cardPresent()) { unmount(); return; }

    Result result;
    if (action == Action::Load && selected[0])
        result = folder ? enter() : load(link);
    else
        result = browse(action == Action::Load ? Action::Open : action);

    if (!cardPresent()) unmount();
    else publish(result);
}
}
#endif
