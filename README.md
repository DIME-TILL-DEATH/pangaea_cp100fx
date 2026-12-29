# CP100FX — STM32 firmware

This repository contains the STM32-side firmware for the CP100FX guitar processor. The STM32 application manages product-level functions and coordinates the dedicated SHARC DSP in normal product modes.

[Контракт управления](docs/control-architecture.md) описывает панель, USB Serial, MIDI, дескрипторы и передачу параметров. [Загрузка и SPI](docs/dsp-control.md) описывает платозависимые настройки и испытания.

[Выбор и загрузка A2-Full с карты памяти](docs/nam-browser.md) для DEV_BOARD и MONO.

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
- `MONO` and `DEV_BOARD` use the [paired control protocol](docs/dsp-control.md) without automatically loading presets. Place `Pangaea_CP100FX_NAM_MONO.ldr` for MONO and `Pangaea_CP100FX_NAM_DEV.ldr` for DEV_BOARD in `src/application/`. Supply a binary SPI Master LDR built for the selected board. There is no fallback to either old mono image.

## Where to start
- [Agent instructions](AGENTS.md) — mandatory workflow and cross-repository rules.
- [Input and DSP control review](docs/control-architecture.md) — proposed architecture and migration.
- [Current handoff](Handoff.md) — current DEV_BOARD workflow, status and test limitations.
- [STM32 startup](src/application/main.cc)
- [SHARC interface and loader](src/application/periphery/sharc.cc)
- [Codec setup](src/application/periphery/codec.cc)
- [Build configuration](src/options.mk)

## DEV_BOARD and MONO startup

Build with `make -C src MODIFICATION=DEV_BOARD` or `make -C src MODIFICATION=MONO` and the sibling SDK_embedded. Use the [matching DSP](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/tree/dev) configured for DEV_BOARD or MONO_MODEL, respectively. Both images can coexist. Clean the build when switching boards. On DEV_BOARD connect XP2-43 to XP2-30.

The MCU sends the LDR once, waits for READY, reads DSP1 and writes MASTER/EXPRESSION 127/127 before starting the codec. A compatible DXE can subsequently replace the DSP program through CCES without resetting STM32. See [controls, startup and scope checks](docs/dsp-control.md).

Run `sh tests/dsp/run.sh` with both repositories side by side and `sh tests/codec/run.sh`. The owner confirmed the DEV_BOARD bring-up stage on 2026-12-28 after the SPI handshake fix. Startup diagnostics are always enabled for DEV_BOARD; a startup failure prevents the main menu until MCU restart. Detailed NAM switching and MONO qualification remain separate checks.

Feature branch: [IR 4096 browser and controls](docs/ir-browser.md), paired SHARC feature/ir-fira.

## USB audio development branch

USB uses [TinyUSB](https://github.com/hathach/tinyusb) 0.18.0 (MIT), integrated in `src/libusb` with the CP100FX SDK compatibility layer. Its sources and local adaptations are tracked directly in this repository; no submodule initialization is needed. See [integration notes](src/libusb/README.md) and [USB stage 1](docs/usb-audio.md) for the three separate Serial, USB drive and USB Audio profiles, CDC API and bench checks.
