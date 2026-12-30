#pragma once
// Compatibility selection for the current legacy Stereo LDR. The public
// control API is independent of hardware variant.
#ifndef CP100FX_DSP3
#if defined(__STEREO_MOD__)
#define CP100FX_DSP3 0
#else
#define CP100FX_DSP3 1
#endif
#endif
