#pragma once
#include "appdefs.h"
#include "ff.h"

namespace DirectoryEntries
{
struct Position
{
	unsigned index, total;
}; // index=0 for folders
inline bool parent(const char* name)
{
	return name[0] == '.' && name[1] == '.' && !name[2];
}
inline int compare(const char* a, bool af, const char* b, bool bf)
{
	if (parent(a) != parent(b)) return parent(a) ? -1 : 1;
	if (af != bf) return af ? -1 : 1;
	return kgp_sdk_libc::strcmp(a, b);
}
inline bool extension(const char* name, const char* lower)
{
	const char* ext = nullptr;
	for (const char* p = name; *p; ++p) if (*p == '.') ext = p;
	if (!ext || ext == name) return false;
	++ext;
	while (*ext && *lower)
	{
		char c = *ext++;
		if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
		if (c != *lower++) return false;
	}
	return !*ext && !*lower;
}
// Filter only files. Directories are always visible; dot entries are normalized.
// No GUI, selection or file loading dependency.
template<class Filter, class Visitor, class Present>
FRESULT scan(const char* path, bool includeParent, Filter filter, Visitor visit, Present present)
{
	DIR dir;
	FRESULT result = f_opendir(&dir, path);

	if (result != FR_OK) return result;

	FILINFO info = {};
	char longName[_MAX_LFN + 1] = {};
	info.lfname = longName;
	info.lfsize = sizeof longName;

	if (includeParent) visit("..", true);
	while (present())
	{
		longName[0] = 0;
		result = f_readdir(&dir, &info);
		if (result != FR_OK || !info.fname[0]) break;

		if (info.fattrib & (AM_HID | AM_SYS)) continue;
		const char* name = *longName ? longName : info.fname;
		if ((name[0] == '.' && !name[1]) || parent(name)) continue;
		const bool folder = (info.fattrib & AM_DIR) != 0;
		if (folder || filter(name)) visit(name, folder);
	}

	const FRESULT closed = f_closedir(&dir);
	return result != FR_OK ? result : closed;
}

// Generic bounded-memory sorted cursor. The selected file's ordinal counts
// matching files only; navigation is not constrained by any list cache.
enum class Step
{
	Open,
	Previous,
	Next,
	Exact
};
template<class Filter, class Present>
FRESULT select(const char* path, bool includeParent, Filter filter, Present present,
			   Step step, char (&selected)[_MAX_LFN + 1], bool& folder, Position& position)
{
	char candidate[_MAX_LFN + 1] = {};
	bool found = false, candidateFolder = false;
	const bool backwards = step == Step::Previous;
	unsigned count = 0, before = 0;
	const bool hadSelection = selected[0] != 0;
	const bool wasFolder = folder;

	auto consider = [&](const char* name, bool isFolder)
	{
		const int order = compare(name, isFolder, selected, folder);
		if (!isFolder)
		{
			++count;
			if (order < 0) ++before;
		}

		if (!order) found = true;
		if (step == Step::Exact || (step == Step::Open && found)) return;
		if (step != Step::Open && hadSelection && (backwards ? order >= 0 : order <= 0))
			return;

		const int rank = compare(name, isFolder, candidate, candidateFolder);
		if (!candidate[0] || (backwards ? rank > 0 : rank < 0))
		{
			kgp_sdk_libc::strcpy(candidate, name);
			candidateFolder = isFolder;
		}
	};

	const FRESULT result = scan(path, includeParent, filter, consider, present);
	if (result != FR_OK || !present()) return result;

	position.total = count;
	if (candidate[0] && !(step == Step::Open && found))
	{
		kgp_sdk_libc::strcpy(selected, candidate);
		folder = candidateFolder;
		position.index = folder ? 0u : step == Step::Open ? 1u :
			!hadSelection ? (backwards ? count : 1u) :
			backwards ? before : before + (found && !wasFolder ? 2u : 1u);
	}
	else if (!found)
	{
		selected[0] = 0;
		folder = false;
		position.index = 0;
	}
	else position.index = folder ? 0u : before + 1u;

	return result;
}
}
