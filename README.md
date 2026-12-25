# CP100FX — STM32 firmware

This repository contains the STM32-side firmware for the CP100FX guitar processor. The STM32 application manages product-level functions and coordinates the dedicated SHARC DSP in normal product modes.

## Responsibilities
The STM32 firmware is responsible for:
- startup and peripheral initialization;
- display, user interface, encoders, footswitches and expression input;
- preset and system settings management;
- EEPROM, external flash and SD-card/file-system operations;
- MIDI and controller handling;
- AK4621 codec initialization;
- in normal STEREO/MONO operation, loading SHARC firmware and transferring presets, cabinet/IR data and DSP parameters over SPI.

The DSP audio processing runs on the ADSP-21489. It is not implemented in this repository.

## Two-repository architecture

| Repository | Responsibility |
|---|---|
| [pangaea_cp100fx](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx) | STM32 application, UI, storage, MIDI, codec control, SHARC boot and host-side protocol |
| [cp100fx-SHARC](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC) | ADSP-21489 firmware, audio clocks, SPORT/DMA audio I/O, DSP processing and SHARC-side SPI protocol |

## Build variants and current development mode

Select the hardware variant using `MODIFICATION` in `src/options.mk`:

- `STEREO` — normal STM32-controlled SHARC boot and runtime SPI protocol.
- `MONO` — normal STM32-controlled SHARC boot and runtime SPI protocol.
- `DEV_BOARD` — CCES starts the DSP, STM32 owns the codec and the [paired control protocol](docs/dsp-control.md). No preset bank or automatic preset selection at startup.

## Where to start
- [Agent instructions](AGENTS.md) — mandatory workflow and cross-repository rules.
- [Current handoff](Handoff.md) — current DEV_BOARD workflow, status and test limitations.
- [STM32 startup](src/application/main.cc)
- [SHARC interface and loader](src/application/periphery/sharc.cc)
- [Codec setup](src/application/periphery/codec.cc)
- [Build configuration](src/options.mk)

## DEV_BOARD startup

Build with `make -C src` and the sibling SDK_embedded. Run the [matching DSP](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/tree/feature/dsp-module-framework) in CCES with XP2-43 connected to XP2-30. Both processors can start in either order. The MCU cannot yet supply the new SHARC image on cold power-up.

STM32 holds PB8 low until PC15 indicates readiness and SPI verifies DSP1 and the gain pair. Reloading only the DSP repeats this sequence with the last requested levels. PC0 is reserved for DSP reset, so the production expression ADC path is disabled. See [startup sequence, commands and scope checks](docs/dsp-control.md).

Run `sh tests/dsp/run.sh` with both repositories side by side and `sh tests/codec/run.sh`. Hardware validation is pending.
