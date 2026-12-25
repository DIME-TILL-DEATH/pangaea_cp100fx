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
- `DEV_BOARD` — hardware bring-up mode. SHARC firmware is loaded and started directly from CCES using the programmer; the SHARC build uses its own `CP100FX_STANDALONE_BRINGUP=1`. STM32 initializes its available peripherals and configures AK4621 through SPI2, and leaves DSP boot and reset to CCES. Runtime control is opt-in.

With the default DSP_SPI_CONTROL=0, the DEV_BOARD SHARC task remains as a command-queue sink to keep existing application callers valid. PB14, the DEV_BOARD SHARC chip-select, is kept inactive while SPI2 is used for codec register writes.

## Where to start
- [Agent instructions](AGENTS.md) — mandatory workflow and cross-repository rules.
- [Current handoff](Handoff.md) — current DEV_BOARD workflow, status and test limitations.
- [STM32 startup](src/application/main.cc)
- [SHARC interface and loader](src/application/periphery/sharc.cc)
- [Codec setup](src/application/periphery/codec.cc)
- [Build configuration](src/options.mk)

## Paired DEV_BOARD control

Set `DSP_SPI_CONTROL=1` for both builds to enable the [bidirectional SPI bench](docs/dsp-control.md). After codec startup TSharcTask shares SPI2 with the DSP. PC15 goes high during the data phase while PB14 is asserted. Run `sh tests/dsp/run.sh` with both repositories side by side. Hardware validation is pending.

## DEV_BOARD audio startup

Use the [paired SHARC branch](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/tree/feature/dsp-module-framework) with DEV_BOARD standalone and jumper XP2-43 to XP2-30. Older DSP builds keep READY high and will leave the codec in reset.

- PC15 is pulled high while the DSP is absent. PB8 holds AK4621 in reset. The UI can run while waiting for CCES.
- SHARC holds DAI_P07 low after 64 completed DMA blocks. TSharcTask polls the level with a three-tick queue timeout at 1 kHz. A high sampled outside a DSP exchange restarts the sequence. A debugger halt that leaves READY low does not signal a reload.
- After at least 5 ms low, PB8 rises. After at least 100 ms the task writes 0xA264 then 0xA103 (0xA102 if muted). After another 15 ms it sends 0xA301. Tuner and USB mute requests are applied by the same task.
- Check both power-up orders, STM32 reset and a fresh DXE load. Scope PC15, PB8, SDTO and SDTI, then check stereo audio with an input signal. Confirm no SPI2 codec writes while waiting.

Run `sh tests/codec/run.sh` for host GPIO/SPI tests of the codec driver. Target builds require the sibling SDK_embedded tree.
