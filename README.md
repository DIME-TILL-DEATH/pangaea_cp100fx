# CP100FX — STM32 firmware

This repository contains the STM32-side firmware for the CP100FX guitar processor. The STM32F4 application manages product-level functions and coordinates the dedicated SHARC DSP.

## Responsibilities
The STM32 firmware is responsible for:
- startup and peripheral initialization;
- display, user interface, encoders, footswitches and expression input;
- preset and system settings management;
- EEPROM, external flash and SD-card/file-system operations;
- MIDI and controller handling;
- AK4621 codec initialization;
- in normal operation, loading SHARC firmware and transferring presets, cabinet/IR data and DSP parameters over SPI.

The DSP audio processing runs on the ADSP-21489. It is not implemented in this repository.

## Two-repository architecture

| Repository | Responsibility |
|---|---|
| [pangaea_cp100fx](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx) | STM32 application, UI, storage, MIDI, codec control, SHARC boot and host-side protocol |
| [cp100fx-SHARC](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC) | ADSP-21489 firmware, audio clocks, SPORT/DMA audio I/O, DSP processing and SHARC-side SPI protocol |

The repositories are parts of one device, not independent products. Changes to SPI commands, boot/loading sequence, ready handshake, audio format, sample rate or parameter layout must be coordinated.

## Current development focus
The current system bring-up priority is to establish and verify audio pass-through on SHARC hardware before resuming DSP feature work. See the [SHARC bring-up guide](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/blob/dev/docs/bring-up-pass-through.md) and its [handoff](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/blob/dev/Handoff.md).

The branch [test/shrac-standalone-bringup](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/tree/test/shrac-standalone-bringup) enables `CP100FX_SHARC_STANDALONE_BRINGUP` in `src/options.mk`. In this mode, STM32 still performs its normal peripheral/application startup and calls `CODEC_Start()`, but configures the shared SPI2 bus as master for AK4621 register writes, but skips SHARC loader transfer, preset/data loading and runtime SPI transfers. The SHARC task remains as a command-queue sink so existing application callers remain valid, but queued commands are discarded in this mode. Program the SHARC separately with the standalone image before using this STM32 build. This avoids waiting for the ready handshake that the current SHARC standalone bring-up does not generate.

Set `CP100FX_SHARC_STANDALONE_BRINGUP=0` and rebuild to restore the normal STM32-controlled SHARC boot/SPI path.

## Where to start
- [Agent instructions](AGENTS.md) — mandatory workflow and cross-repository rules.
- [Current handoff](Handoff.md) — current standalone mode, status and test limitations.
- [STM32 startup](src/application/main.cc)
- [SHARC interface and loader](src/application/periphery/sharc.cc)
- [Codec setup](src/application/periphery/codec.cc)
- [Build configuration](src/options.mk)
