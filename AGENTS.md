# Agent instructions — CP100FX STM32

## Start here
1. Read this file.
2. Read [Handoff.md](Handoff.md) for current state, blockers and next task.
3. Read [README.md](README.md) for project purpose, architecture and build variants.
4. Before changing behavior, inspect the current implementation and its callers. This handoff is not a substitute for source review.

## Project boundaries
This repository contains the STM32 firmware for CP100FX. It owns device startup, UI, controls, presets and storage, MIDI, codec setup, and communication with the ADSP-21489 SHARC DSP.

The SHARC firmware is maintained separately:
- [cp100fx-SHARC repository](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC)
- Coordinate changes to the SPI protocol, boot sequence, ready/handshake behavior, audio format and DSP parameters across both repositories.
- Do not silently change one side of a shared protocol. Document both ends and keep implementations compatible.

## Current development priority
The current hardware bring-up workflow is selected by `MODIFICATION=DEV_BOARD` in `src/options.mk`. Do not add a separate STM32 standalone flag.

In DEV_BOARD, SHARC firmware is loaded and started directly from CCES through the programmer. The SHARC firmware has its own `CP100FX_STANDALONE_BRINGUP=1` build option. STM32 initializes its available peripherals and configures AK4621 through SPI2. It must not reset or boot SHARC. Default DSP_SPI_CONTROL=0 initializes PB14 inactive. Paired DSP_SPI_CONTROL=1 enables the [bench protocol](docs/dsp-control.md) in src/application/dsp_control after codec startup. PC15 doubles as data grant inside a frame.

DEV_BOARD waits for the persistent active-low audio READY level on PC15 in TSharcTask before releasing AK4621 PDN. Do not use the production SPI edge handshake here.

STEREO and MONO retain the normal STM32-controlled SHARC boot and SPI protocol. Keep these paths unchanged unless explicitly requested.

Do not start new DSP effects or broad refactoring unless explicitly requested. Prefer the smallest coherent change needed to unblock and verify the current hardware stage.

## Source map
- src/application/main.cc — startup order and FreeRTOS task creation.
- src/application/periphery/sharc.cc — SHARC reset/loader, ready handshake, SPI data/parameter transfers and board-specific READY/RESET/CS pins (DEV_BOARD: PC15/PC0/PB14; MONO/STEREO: PB9/PA0/PA1).
- src/application/periphery/codec.cc — AK4621 power-up/register writes and board-specific PDN/CS pins (DEV_BOARD: PB8/PB9; MONO/STEREO: PA10/PC7).
- src/application/periphery/gpio.cc — encoder and peripheral pins; DEV_BOARD uses encoder PC4/PC5/PC6, initializes PB14 inactive, and keeps PC7 (MCLKI) input/Hi-Z. SPI2 pins are PB13/PC2/PC3.
- src/application/tasks/sharc_task.cc — queued runtime commands to SHARC.
- src/application/system.h and related system files — system parameters and configuration.
- src/options.mk — target platform, firmware version, hardware variant and FreeRTOS options.

## Engineering rules
- Preserve project conventions and avoid unrelated formatting or refactoring.
- Keep documentation synchronized with behavior changes, especially startup, pin/clock ownership, SPI framing, handshake and build variants.
- Distinguish source-confirmed facts, calculated expectations, bench measurements and assumptions. Never present expected clock rates or untested behavior as measured/working.
- Do not claim a build, test, flash or hardware check was performed unless it actually was. Record exact commands and results where available.
- When changing a shared STM32↔SHARC contract, link the matching SHARC source/docs and state what must be changed or verified on the other side.
- Group related changes into a meaningful commit; do not create a commit for every small step.
