# CP100FX — STM32 firmware

STM32F405 manages startup, panel/display, encoders, footswitches, MIDI, expression, presets, storage, USB and AK4621. Real-time audio processing runs on the ADSP-21489 in the separate [cp100fx-SHARC repository](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC).

## Current dev

DEV_BOARD and MONO use [DSP3](docs/spi-control.md) with SHARC dev. A2-Full is the implemented profile: EQ1 → FX1 → NAM → Gate → IR → EQ2 → FX2 → RV (reserved). The device has independent EQ/FX instances, slot-based parameter management and a shared module catalogue. Classic and A2-Light are defined preset types, but switching the DSP3 audio profile and the new persistent preset format are not implemented. STEREO retains the legacy LDR and menu.

The [control architecture](docs/control-architecture.md) describes the runtime model, module-owned schemas, preset configurations, existing UI/Console/MIDI setters, delivery and acknowledgement. Gate/IR retain the old public entry points; generic remote slot commands remain future work.

The A2-Full modules screen keeps six icons GT/FX1/NAM/IR/FX2/RV. FX groups open EQ and effect editors; CPU is the measured average Audio ISR load, not whole-core utilization. RV is a placeholder. [NAM](docs/nam-browser.md) and [IR4096](docs/ir-browser.md) browsers share filtered directory navigation, sorting, file count and unsupported-format warnings. Neither menu performs SPI or owns file buffers.

## Build and startup

Select `MODIFICATION` in src/options.mk, use the existing SDK_embedded sibling repository and clean when switching hardware:

| MODIFICATION | LDR in src/application | Backend |
|---|---|---|
| DEV_BOARD | Pangaea_CP100FX_NAM_DEV.ldr | DSP3, SHARC DEV_BOARD |
| MONO | Pangaea_CP100FX_NAM_MONO.ldr | DSP3, SHARC MONO_MODEL |
| STEREO | Pangaea_CP100FX_stereo.ldr | legacy |

`make -C src MODIFICATION=DEV_BOARD` or `make -C src MODIFICATION=MONO`. Supply the matching board-specific SPI Master Boot LDR from [SHARC dev](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/tree/dev). Upgrade both processors together; no fallback to an incompatible INFO signature. DEV_BOARD requires XP2-43 ↔ XP2-30.

The MCU sends LDR once, waits for READY, reads DSP3 INFO and writes MASTER/EXPRESSION 127/127 before starting the codec. Presets and containers are not loaded automatically. Compatible DXE reload through CCES restores scalars on reconnect without another LDR; NAM/IR files must be reloaded. [Startup, wiring and diagnostics](docs/dsp-control.md).

## Verification

Run `sh tests/dsp/run.sh` with the two repositories side by side, `sh tests/codec/run.sh`, and `sh tests/usb/run.sh` for USB. [Latest pre-squash paired host CI](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/actions/runs/52729352068) passed; the workflow checks identical wire.h, real paired control code with host shims, slot assignment, menu behavior, directory navigation and NAM/IR transfer. STEREO syntax is checked separately. Owner confirmed the DEV_BOARD bring-up on 28.12.2026 and operation of the subsequent DSP3 scheme on the device. Exact target image and full coverage were not recorded; latest target build/stack/heap/MAP and complete board acceptance remain open.

## USB

[TinyUSB 0.18.0](src/libusb/README.md) (MIT), vendored device-only subset with the SDK adapter. Three mutually exclusive profiles: Serial port (CDC + Notification), USB drive (exclusive DataFlash MSC), USB audio (UAC2 async explicit feedback, synthetic capture/playback sink). Physical I2S audio integration and composite CDC + UAC2 research remain separate. [USB design and acceptance](docs/usb-audio.md).

## Documentation

[Documentation index](docs/README.md) · [ROADMAP](ROADMAP.md) · [AGENTS](AGENTS.md) · [Handoff](Handoff.md) · [DIME Eclipse formatter](DIME-format.xml).

Permanent preset storage is a separate [architecture design](docs/preset-persistent-storage-design.md), not the active file format.
