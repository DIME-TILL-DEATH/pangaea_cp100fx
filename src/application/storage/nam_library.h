#pragma once
#ifdef __MONO_MOD__
#include "appdefs.h"
#include "ff.h"
#include "../dsp_control/nam_transfer.h"

namespace Nam
{
enum class Action
{
	Open,
	Previous,
	Next,
	Load
};

enum class ProfileKind : uint8_t
{
	Unknown,
	Full,
	Light,
	Other
};

struct View
{
	Result state;
	unsigned percent;

	char name[_MAX_LFN + 1];
	char directory[_MAX_LFN + 1];
	bool json;
	bool folder;
	unsigned revision;

	unsigned fileIndex, fileCount;

	ProfileKind profile;
	bool unsupported;
};

// Only FileSystemTask traverses FatFs. UI receives a short copy by value.
class Library
{
	char directory[_MAX_LFN + 1] = "0:/NAM";
	char selected[_MAX_LFN + 1] = {};
	bool folder = false;
	unsigned fileIndex = 0, fileCount = 0;

	ProfileKind profile = ProfileKind::Unknown;
	bool unsupported = false;

	void inspectSelection();

	unsigned revision = 0;
	View display = {};
	uint16_t generation = 0;
	volatile bool removed = true;

	Result browse(Action action);
	Result enter();
	Result load(Link& link);
	void publish(Result result);

public:
	View view() const;
	void progress(Result result, unsigned percent);
	void mounted()
	{
		removed = false;
	}
	void cancelRead()
	{
		removed = true;
	}
	bool cardPresent() const
	{
		return !removed;
	}
	void unmount();
	void perform(Action action, Link& link);
};
}
#endif
