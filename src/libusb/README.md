# TinyUSB for CP100FX

This directory contains a vendored device-only subset of [TinyUSB 0.18.0](https://github.com/hathach/tinyusb/tree/86ad6e56c1700e85f1c5678607a762cfe3aa2f47), upstream commit 86ad6e56c1700e85f1c5678607a762cfe3aa2f47, MIT [license](LICENSE). Original source hierarchy and copyright headers preserved. The SDK's existing libusb GNUmakefile compiles real .c files directly; no .c includes, no Git submodule or automatic upstream updates. Only CDC, MSC, audio, device core, common FIFO, FreeRTOS/none OSAL and STM32 Synopsys DWC2 are included. Host classes, other MCU ports and examples are not imported.

## Local changes to retain on upstream update

- common/tusb_common.h: TU_CP_LIBC(name) selection for tu_memclr, tu_memset_s, tu_memcpy_s. Defaults to C ABI (global qualified in C++).
- class/cdc/cdc_device.h: same selection for tud_cdc_n_write_str.
- device/dcd.h: same selection for setup-event copy.
- portable/synopsys/dwc2/dwc2_stm32.h: endpoint count and FIFO size fallback macros for older STM32F4 CMSIS in SDK_embedded, formerly in .c wrappers. On STM32F4, `dwc2_ahb_clock_hz()` reads `RCC_GetClocksFreq().HCLK_Frequency` through StdPeriph for turnaround and remote wakeup; SDK_embedded does not provide the CMSIS SystemCoreClock variable. No additional cached clock or SDK changes. The STM32F4 controller table is FS-only (rhport 0, OTG_FS_IRQn, four endpoint numbers, 1280 bytes FIFO). If the older CMSIS does not define USB_OTG_FS_PERIPH_BASE, fall back to the same 0x50000000 address used by the legacy ST USB library (RM0090). Never allow HS to occupy rhport 0 just because its CMSIS macro is present.

- portable/synopsys/dwc2/dcd_dwc2.c: F405 uses GCCFG.NOVBUSSENS, not the newer GOTGCTL B-valid override. PA9 remains the application's cable-presence input. Force device mode and wait the legacy driver's 50 ms interval before device register configuration and attach.

Firmware C++ includes [tinyusb_sdk.h](../application/usb/tinyusb_sdk.h), not raw tusb.h: this selects kgp_sdk_libc:: functions even when SDK and standard C declarations coexist. The C library and C descriptors use the normal C ABI; main.cc supplies SDK libc wrappers. No change to SDK_embedded required.

Application code and configuration live in [application/usb](../application/usb) and [include/tusb_config.h](../include/tusb_config.h). USB task lifecycle remains in application/tasks. See [USB architecture and CDC API](../../docs/usb-audio.md).

Future imports must be deliberate: compare against the pinned upstream tree, preserve the license, reapply local adaptations, and run tests/usb/run.sh plus the target build. Ordinary git pull retrieves the exact integrated sources.
