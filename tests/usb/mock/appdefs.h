#pragma once
#include <stddef.h>
#include <string.h>

// Reproduce the SDK's C++ overloads visible alongside the C libc.
namespace kgp_sdk_libc {
extern unsigned copies, fills, lengths;
inline void* memcpy(void* dst, const void* src, size_t count)
{
    ++copies;
    return ::memcpy(dst, src, count);
}
inline void* memset(void* dst, int value, size_t count)
{
    ++fills;
    return ::memset(dst, value, count);
}
inline size_t strlen(const char* s)
{
    ++lengths;
    return ::strlen(s);
}
}
using namespace kgp_sdk_libc;
