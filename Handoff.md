# Handoff — feature/usb-audio

- Base: feature/ir-control at 54d5a17 (includes nested NAM browser and invalid IR fixes). SHARC pair unchanged: feature/ir-fira.
- TinyUSB 0.18.0 vendored directly in src/libusb; SDK C++ libc adapter and older CMSIS capacity definitions retained. Existing USB selection menu: Audio + Serial (CDC without notification + UAC2) or Usb drive (exclusive DataFlash MSC).
- LegacyModulesMenu restored from main preset screen; SB4 Down, SB5 Up unchanged. A2FullModulesMenu retained in source.
- USB audio synthetic stereo PCM16/48 kHz capture, playback sink and fixed feedback. No I2S/DSP audio integration.
- Existing Console API and preset storage backend retained; MSC local storage access blocked until reset.
- Build with sibling SDK_embedded, no submodule. Owner reported ambiguous memset/memcpy/strlen in TinyUSB headers; patched explicit SDK selection for C++ and application MSC copies. Owner's next build reached linking and reported missing SystemCoreClock; removed that dependency from the STM32F4 USB hardware/driver path using RCC_GetClocksFreq (HCLK). Owner's next build reached hardware initialization; HardFault in check_dwc2 at GSNPSID read. Made STM32F4 DWC2 FS-only with legacy base fallback and RCC readback/DSB; exact fault address and hardware confirmation still pending. See [USB stage 1](docs/usb-audio.md) for checks. Do not start I2S work before approval.
