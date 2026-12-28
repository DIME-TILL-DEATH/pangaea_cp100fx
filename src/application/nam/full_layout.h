#pragma once
#include <stdint.h>

// Fixed A2-Full placement from SHARC nam_a2_full_pack.place() at MODEL_BASE.
// Addresses count 32-bit words. Paired tests compare every emitted octet.
namespace Nam {
namespace Layout {
constexpr unsigned channels = 8, headTaps = 16, maxKernel = 15;
constexpr uint32_t model = 0xc0100, input = 0xe7eb8, terminal = 0xe7f42;

struct Layer {
    uint16_t kernel, dilation;
    uint32_t history, weights;
    unsigned row() const { return kernel * channels; }
    unsigned historyWords() const { return ((kernel - 1) * dilation + 1) * channels; }
    unsigned step() const { return 2 + (kernel - 1) * (dilation - 1) * channels; }
};
constexpr Layer layers[] = {
    {  6,   1, 0xb8348, 0xe7ce8 },
    {  6,   3, 0xb8150, 0xe7368 },
    {  6,   7, 0xb7df0, 0xe6df8 },
    {  6,  17, 0xe5d58, 0xb8eca },
    {  6,  41, 0xe4ac0, 0xb871a },
    {  6, 101, 0xb4560, 0xe64e8 },
    {  6, 239, 0xe0000, 0xb8378 },
    {  6,   1, 0xe62b8, 0xb926a },
    {  6,   3, 0xb81d0, 0xe7538 },
    {  6,   7, 0xb7f10, 0xe6fc8 },
    {  6,  17, 0xb7b40, 0xe6c28 },
    {  6,  41, 0xe5130, 0xb88ea },
    {  6, 101, 0xb5530, 0xe66b8 },
    {  6, 239, 0xb2000, 0xe6318 },
    { 15,   1, 0xb82d0, 0xe78d8 },
    { 15,  13, 0xe57a0, 0xb8aba },
    {  6,   1, 0xe62e8, 0xb943a },
    {  6,   3, 0xb8250, 0xe7708 },
    {  6,   7, 0xb8030, 0xe7198 },
    {  6,  17, 0xe6008, 0xb909a },
    {  6,  41, 0xb74d0, 0xe6a58 },
    {  6, 101, 0xb6500, 0xe6888 },
    {  6, 239, 0xe2560, 0xb8548 },
};
constexpr unsigned layerCount = sizeof layers / sizeof layers[0];
}
}
