#pragma once
#include <stdint.h>

namespace DspBoot {
struct Image {
    const uint8_t *begin;
    const uint8_t *end;
};

// GNU binary object symbols. DEV_BOARD also defines __MONO_MOD__ for the UI.
extern "C" {
#if defined(__DEV_BOARD__)
extern const uint8_t _binary_Pangaea_CP100FX_NAM_DEV_ldr_start[];
extern const uint8_t _binary_Pangaea_CP100FX_NAM_DEV_ldr_end[];
constexpr Image selectedImage = {_binary_Pangaea_CP100FX_NAM_DEV_ldr_start,
                                 _binary_Pangaea_CP100FX_NAM_DEV_ldr_end};
#elif defined(__MONO_MOD__)
extern const uint8_t _binary_Pangaea_CP100FX_NAM_MONO_ldr_start[];
extern const uint8_t _binary_Pangaea_CP100FX_NAM_MONO_ldr_end[];
constexpr Image selectedImage = {_binary_Pangaea_CP100FX_NAM_MONO_ldr_start,
                                 _binary_Pangaea_CP100FX_NAM_MONO_ldr_end};
#elif defined(__STEREO_MOD__)
extern const uint8_t _binary_Pangaea_CP100FX_stereo_ldr_start[];
extern const uint8_t _binary_Pangaea_CP100FX_stereo_ldr_end[];
constexpr Image selectedImage = {_binary_Pangaea_CP100FX_stereo_ldr_start,
                                 _binary_Pangaea_CP100FX_stereo_ldr_end};
#else
#error "Select DEV_BOARD, MONO or STEREO in options.mk"
#endif
}
}
