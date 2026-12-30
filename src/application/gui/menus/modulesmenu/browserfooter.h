#pragma once
#include "display_task.h"

namespace BrowserPresentation
{
inline unsigned length(const char* text)
{
	unsigned n = 0;
	while (text[n]) ++n;
	return n;
}
inline char* append(char* out, const char* text)
{
	while (*text) *out++ = *text++;
	*out = 0;
	return out;
}
inline char* number(char* out, unsigned value)
{
	char reversed[10];
	unsigned n = 0;
	do { reversed[n++] = char('0' + value % 10); value /= 10; } while (value);
	while (n) *out++ = reversed[--n];
	*out = 0;
	return out;
}
inline void directoryLabel(const char* path, char* out, unsigned capacity)
{
	const char* leaf = path;
	unsigned depth = 0;
	for (const char* p = path; *p; ++p)
	{
		if (*p == '/')
		{
			leaf = p + 1; ++depth;
		}
	}
	unsigned n = 0;
	while (n < depth && n + 1 < capacity) out[n++] = '/';
	while (*leaf && n + 1 < capacity) out[n++] = *leaf++;
	out[n] = 0;
	if ((*leaf || n < depth) && capacity >= 4)
	{
		out[capacity - 4] = out[capacity - 3] = out[capacity - 2] = '.';
		out[capacity - 1] = 0;
	}
}

class Footer
{
	unsigned edges = 0;
	bool previousBlink = false;

	char warning[22] = {};

public:
	void notify(const char* format, bool blink)
	{
		edges = 0;
		previousBlink = blink;
		warning[0] = 0;

		if (!format || !*format) return;
		// 21 cells of the 128-pixel system font; leave room for suffix.
		unsigned n = 0;
		while (format[n] && n < 9u)
		{
			warning[n] = format[n]; ++n;
		}
		append(warning + n, "-UNSUPPORTED");
		edges = 8; // four full blink periods
	}
	bool advance(bool blink)
	{
		if (previousBlink == blink) return false;
		previousBlink = blink;

		if (!edges) return false;
		return --edges == 0;
	}
	void draw(const char* status, unsigned index, unsigned total) const
	{
		unsigned width = Font::symbolsOnLine(Font::fntSystem);
		char line[22] = {};
		if (width >= sizeof line) width = sizeof line - 1;

		if (edges)
		{
			unsigned n = 0;
			while (warning[n] && n < width)
			{
				line[n] = warning[n]; ++n;
			}
		}
		else {
			char counter[25] = {};
			if (index && total) number(append(number(counter, index), " of "), total);
			unsigned count = length(counter);
			if (count > width) count = 0;
			const unsigned left = count ? width - count : width;
			unsigned n = 0;
			while (status[n] && n < left && (!count || n + 1 < left))
			{
				line[n] = status[n]; ++n;
			}
			if (count)
			{
				while (n < left) line[n++] = ' ';
				for (unsigned i = 0; i < count; ++i) line[n++] = counter[i];
			}
		}

		DisplayTask->ClearString(0, 3, Font::fntSystem, width);
		if (line[0]) DisplayTask->StringOut(0, 3, Font::fntSystem, Font::fnsNormal, line);
	}
};
}
