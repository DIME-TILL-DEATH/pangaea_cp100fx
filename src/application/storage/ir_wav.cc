#ifdef __MONO_MOD__
#include "ir_wav.h"
#include "../dsp_control/wire.h"
namespace Ir
{
static uint32_t u32(const uint8_t* p)
{
	return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24;
}
static uint16_t u16(const uint8_t* p)
{
	return uint16_t(p[0]) | uint16_t(p[1]) << 8;
}
static bool tag(const uint8_t* p, const char* s)
{
	return p[0] == s[0] && p[1] == s[1] && p[2] == s[2] && p[3] == s[3];
}
static bool read(FIL& f, uint32_t offset, uint8_t* dest, unsigned size)
{
	UINT n = 0;
	return f_lseek(&f, offset) == FR_OK && f_read(&f, dest, size, &n) == FR_OK && n == size;
}
bool readWav(FIL& f, uint8_t* pcm, WavFormat* detected)
{
	if (detected) *detected = WavFormat{};

	uint8_t h[16];
	if (!pcm || f_size(&f) < 12 || !read(f, 0, h, 12) || !tag(h, "RIFF") || !tag(h + 8, "WAVE")) return false;

	const uint32_t riff = u32(h + 4);
	if (riff < 4 || riff > f_size(&f) - 8) return false;
	const uint32_t end = riff + 8;
	uint32_t pos = 12, dataPos = 0, dataSize = 0;
	bool format = false;

	while (end - pos >= 8)
	{
		if (!read(f, pos, h, 8)) return false;
		const uint32_t size = u32(h + 4);
		pos += 8;

		if (size > end - pos || (size & 1u)>end - pos - size) return false;

		if (tag(h, "fmt "))
		{
			if (format || size < 16 || !read(f, pos, h, 16)) return false;
			const WavFormat info = {u32(h + 4), u16(h + 14), u16(h + 2), u16(h),
				u16(h) != 1 || u16(h + 2) != 1 || u32(h + 4) != 48000 || u16(h + 14) != 24};
			if (detected) *detected = info;
			if (info.unsupported || u32(h + 8) != 144000 || u16(h + 12) != 3) return false;
			format = true;
		}
		else if (tag(h, "data"))
		{
			if (dataPos || !size || size % 3u) return false;
			dataPos = pos;
			dataSize = size;
		}

		if (format && dataPos) break;
		pos += size + (size & 1u);
	}

	if (!format || !dataPos) return false;
	const unsigned n = dataSize > IR_IMAGE_BYTES ? unsigned(IR_IMAGE_BYTES) : unsigned(dataSize);
	for (unsigned i = 0; i < IR_IMAGE_BYTES; ++i) pcm[i] = 0;

	for (unsigned i = 0; i < n;)
	{
		const unsigned count = n - i > 512u ? 512u : n - i;
		if (!read(f, dataPos + i, pcm + i, count)) return false;
		i += count;
	}

	return true;
}
}
#endif
