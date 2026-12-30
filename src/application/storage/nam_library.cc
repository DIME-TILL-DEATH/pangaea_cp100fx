#ifdef __MONO_MOD__
#include "nam_library.h"
#include "../nam/full_image.h"
#include "directory_entries.h"
#include "../json/nam_reader.h"

namespace Nam
{
static const char root[] = "0:/NAM";

enum class Format
{
	Unknown,
	Binary,
	Json
};

static Format format(const char* name)
{
	using DirectoryEntries::extension;
	if (extension(name, "nam")) return Format::Json;
	if (extension(name, "bin") || extension(name, "n2p1")) return Format::Binary;
	return Format::Unknown;
}
static bool accepts(const char* name)
{
	return format(name) != Format::Unknown;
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
	next.fileIndex = fileIndex;
	next.fileCount = fileCount;
	next.profile = profile;
	next.unsupported = unsupported;

	for (unsigned i = 0; i + 1 < sizeof next.name && selected[i]; ++i)
		next.name[i] = selected[i];

	kgp_sdk_libc::strcpy(next.directory, directory);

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

	fileIndex = fileCount = 0;
	profile = ProfileKind::Unknown;
	unsupported = false;

	publish(Result::NoCard);
}

Result Library::browse(Action action)
{
	using DirectoryEntries::Step;
	DirectoryEntries::Position position{};
	const Step step = action == Action::Previous ? Step::Previous :
					  action == Action::Next ? Step::Next : Step::Open;
	const FRESULT result = DirectoryEntries::select(directory,
		kgp_sdk_libc::strcmp(directory, root) != 0, accepts,
		[&]() { return cardPresent(); }, step, selected, folder, position);
	if (!cardPresent()) return Result::NoCard;
	if (result != FR_OK) return result == FR_NO_PATH ? Result::NoDirectory : Result::FileError;

	fileIndex = position.index;
	fileCount = position.total;

	return selected[0] ? Result::Selected : Result::Empty;
}

Result Library::enter()
{
	char previous[_MAX_LFN + 1];
	char previousSelection[_MAX_LFN + 1];
	kgp_sdk_libc::strcpy(previous, directory);
	kgp_sdk_libc::strcpy(previousSelection, selected);

	if (DirectoryEntries::parent(selected))
	{
		if (!kgp_sdk_libc::strcmp(directory, root)) return Result::Selected;
		unsigned end = kgp_sdk_libc::strlen(directory);
		while (directory[end] != '/') --end;
		kgp_sdk_libc::strcpy(selected, directory + end + 1);
		directory[end] = 0;
	}
	else {
		const unsigned length = kgp_sdk_libc::strlen(directory);
		const unsigned nameLength = kgp_sdk_libc::strlen(selected);
		if (length + 1 + nameLength >= sizeof directory) return Result::FileError;
		directory[length] = '/';
		kgp_sdk_libc::strcpy(directory + length + 1, selected);
		selected[0] = 0;
		folder = false;
	}

	const Result result = browse(Action::Open);
	if (result != Result::Selected && result != Result::Empty)
	{
		kgp_sdk_libc::strcpy(directory, previous);
		kgp_sdk_libc::strcpy(selected, previousSelection);
		folder = true;
	}

	return result;
}

// Keep FatFs and the RTOS clock outside the parser and the SPI protocol.
class CardFile : public Json::Input
{
	FIL file;
	Library& owner;
public:
	explicit CardFile(Library& library) : owner(library) {}
	bool open(const char* path)
	{
		return f_open(&file, path, FA_READ) == FR_OK;
	}
	void close()
	{
		f_close(&file);
	}
	uint32_t size() const
	{
		return f_size(&file);
	}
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

void Library::inspectSelection()
{
	profile = ProfileKind::Unknown;
	unsupported = false;

	if (folder || !selected[0] || format(selected) != Format::Json) return;

	char path[sizeof directory + sizeof selected];
	kgp_sdk_libc::strcpy(path, directory);
	const unsigned length = kgp_sdk_libc::strlen(path);
	path[length] = '/';
	kgp_sdk_libc::strcpy(path + length + 1, selected);

	CardFile file(*this);
	if (!file.open(path)) return;

	ModelReader parser(file);
	const ParseResult result = parser.inspect();
	if (result == ParseResult::Ok)
	{
		if (parser.info(Variant::Full).status == ParseResult::Ok) profile = ProfileKind::Full;
		else if (parser.info(Variant::Lite).status == ParseResult::Ok)
		{
			profile = ProfileKind::Light;
			unsupported = true;
		}
	}
	else if (result == ParseResult::Unsupported) {
		profile = ProfileKind::Other;
		unsupported = true;
	}

	file.close();
}

class CardImage : public BinarySource
{
	CardFile& file;
public:
	explicit CardImage(CardFile& source) : file(source) {}
	uint32_t size() const override { return file.size(); }
	bool read(uint8_t* dest, unsigned n) override
	{
		return file.read(dest, n) == int(n);
	}
	bool rewind() override
	{
		return file.seek(0);
	}
};

class LoadProgress : public Progress
{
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
	if (format(selected) == Format::Json)
	{
		result = uploadFull(file, link, generation, observer);
	}
	else {
		CardImage image(file);
		result = upload(image, link, generation, observer);
	}

	file.close();
	return result;
}

void Library::perform(Action action, Link& link)
{
	if (!cardPresent())
	{
		unmount(); return;
	}

	Result result;
	if (action == Action::Load && selected[0])
		result = folder ? enter() : load(link);
	else
		result = browse(action == Action::Load ? Action::Open : action);

	if (!cardPresent())
	{
		unmount(); return;
	}
	if (result == Result::Selected || result == Result::NoFull)
		inspectSelection();
	else if (result == Result::Playing)
	{
		profile = ProfileKind::Full;
		unsupported = false;
	}
	else {
		profile = ProfileKind::Unknown;
		unsupported = false;
	}
	if (!cardPresent()) unmount();
	else publish(result);
}
}
#endif
