#include "tinyusb_sdk.h"
#include "device/dcd.h"
#include <cassert>
#include <cstdio>

namespace kgp_sdk_libc {
unsigned copies, fills, lengths;
}

extern "C" uint32_t tud_cdc_n_write(uint8_t itf, const void* buffer, uint32_t size)
{
    assert(itf == 0 && size == 3 && ::memcmp(buffer, "CDC", 3) == 0);
    return size;
}

int main()
{
    char bytes[8];
    assert(tu_memset_s(bytes, sizeof bytes, 42, sizeof bytes) == 0);
    assert(bytes[0] == 42 && bytes[7] == 42);
    assert(tu_memset_s(bytes, sizeof bytes, 0, sizeof bytes + 1) == -1);

    assert(tu_memcpy_s(bytes, sizeof bytes, "USB", 4) == 0);
    assert(::strcmp(bytes, "USB") == 0);
    assert(tu_memcpy_s(bytes, sizeof bytes, "USB", 9) == -1);
    tu_memclr(bytes, sizeof bytes);
    assert(bytes[0] == 0 && bytes[7] == 0);

    assert(tud_cdc_write_str("CDC") == 3);
    assert(kgp_sdk_libc::fills == 2 && kgp_sdk_libc::copies == 1 &&
           kgp_sdk_libc::lengths == 1);
    std::puts("TinyUSB SDK libc overload checks passed");
}
