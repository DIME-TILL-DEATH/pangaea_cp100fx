# Agent instructions — CP100FX STM32

## Start here
1. Read this file.
2. Read [Handoff.md](Handoff.md) for current state, blockers and next task.
3. Read [README.md](README.md) for project purpose, architecture and links to the SHARC DSP repository.
4. Before changing behavior, inspect the current implementation and its callers. This handoff is not a substitute for source review.

## Project boundaries
This repository contains the STM32 firmware for CP100FX. It owns device startup, UI, controls, presets and storage, MIDI, codec setup, and communication with the ADSP-21489 SHARC DSP.

The SHARC firmware is maintained separately:
- [cp100fx-SHARC repository](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC)
- Coordinate changes to the SPI protocol, boot sequence, ready/handshake behavior, audio format and DSP parameters across both repositories.
- Do not silently change one side of a shared protocol. Document both ends and keep implementations compatible.

## Current development priority
The immediate system-level priority is validating the physical audio path on SHARC (AK4621 ADC → SHARC → AK4621 DAC). The SHARC dev branch currently has a standalone bring-up mode that does not use the normal STM32 preset/SPI handshake.

The current STM32 dev startup still performs SHARC_StartupLoad(), CODEC_Start(), then SHARC_LoadAllData(). The latter waits for falling-edge ready events on PB9. The standalone SHARC bring-up does not generate those events. Treat this as a known integration incompatibility and verify the actual firmware image on the bench before assuming normal STM32 startup can proceed. Do not work around it by removing waits or changing pin behavior without understanding both sides.

Do not start new DSP effects or broad refactoring unless explicitly requested. Prefer the smallest coherent change needed to unblock and verify the current hardware stage.

## Source map
- src/application/main.cc — startup order and FreeRTOS task creation.
- src/application/periphery/sharc.cc — SHARC reset/loader, ready handshake and SPI data/parameter transfers.
- src/application/periphery/codec.cc — AK4621 power-up and register writes.
- src/application/periphery/gpio.cc — pin configuration; PB9 is the SHARC feedback/ready input.
- src/application/tasks/sharc_task.cc — queued runtime commands to SHARC.
- src/application/system.h and related system files — system parameters and configuration.
- src/options.mk — target platform, firmware version, mono/stereo build selection and FreeRTOS options.
- scripts/ — linker/build support.

## Engineering rules
- Preserve project conventions and avoid unrelated formatting or refactoring.
- Keep documentation synchronized with behavior changes, especially startup, pin/clock ownership, SPI framing, handshake and build variants.
- Distinguish source-confirmed facts, calculated expectations, bench measurements and assumptions. Never present expected clock rates or untested behavior as measured/working.
- Do not claim a build, test, flash or hardware check was performed unless it actually was. Record exact commands and results where available.
- When changing a shared STM32↔SHARC contract, link the matching SHARC source/docs and state what must be changed or verified on the other side.
- Group related changes into a meaningful commit; do not create a commit for every small step.
