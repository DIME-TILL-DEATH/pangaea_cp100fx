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
DEV_BOARD and MONO share the [paired SPI protocol](docs/dsp-control.md). Load Pangaea_CP100FX_NAM_DEV.ldr on DEV_BOARD or Pangaea_CP100FX_NAM_MONO.ldr on MONO once per MCU startup. Hold the codec in reset until READY, INFO and the MASTER.PARAMS write. Both levels start at 127. No automatic MASTER reads or preset startup. On CCES reload reconnect with the last requested levels without driving reset or sending another LDR.

Keep board wiring separate. DEV_BOARD reserves PC0 for RESET_DSP, PB14 for DSP CS, PA0..3 for active-low panel buttons and PA4 for DataFlash. STEREO retains its legacy LDR and runtime.

Do not start new DSP effects or broad refactoring unless explicitly requested. Prefer the smallest coherent change needed to unblock and verify the current hardware stage.

## Source map
- src/application/main.cc — startup order and FreeRTOS task creation.
- src/application/periphery/sharc.cc — SHARC reset/loader, ready handshake, SPI data/parameter transfers and board-specific READY/RESET/CS pins (DEV_BOARD: PC15/PC0/PB14; MONO/STEREO: PB9/PA0/PA1).
- src/application/periphery/codec.cc — AK4621 power-up/register writes and board-specific PDN/CS pins (DEV_BOARD: PB8/PB9; MONO/STEREO: PA10/PC7).
- src/application/periphery/panel/ and input/ — board drivers, normalized user input and events.
- src/application/periphery/gpio.cc — encoder and peripheral pins; DEV_BOARD uses encoder PC4/PC5/PC6, keeps PB14 pulled up during boot, and keeps PC7 (MCLKI) input/Hi-Z. SPI2 pins are PB13/PC2/PC3.
- src/application/tasks/sharc_task.cc — queued runtime commands to SHARC.
- src/application/system.h and related system files — system parameters and configuration.
- src/options.mk — target platform, firmware version, hardware variant and FreeRTOS options.

## Обязательный порядок реализации

- Перед любой реализацией прочитать [контракт управления](docs/control-architecture.md), найти существующие реализации аналогичных функций, изучить их вызовы, тесты и поведение на всех платах. Проследить ввод с панели, USB Serial через Console и MIDI до модели, экрана и DSP.
- Сначала определить владельца состояния, зависимости и границы между слоями. Переиспользовать существующие дескрипторы, accessors, setters и очереди. Не добавлять обходных путей из UI, Console или ISR в SPI, дублирующих источников состояния, магических адресов и тесной связанности модулей.
- Если кажется, что существующее решение можно улучшить, обязательно сначала спросить владельца проекта. Объяснить проблему, предложить вариант и перечислить последствия. Дождаться согласования до изменения принятого подхода.
- При изменении управления обновлять контракт и проверки в этом репозитории. Изменения SPI согласовать с парной веткой SHARC и проверить одинаковость wire.h.

## Engineering rules
- Preserve project conventions and avoid unrelated formatting or refactoring.
- Разделять содержимое методов и функций по логическим группам пустой строкой: подготовка состояния, проверки, операции и публикация результата. Не оставлять длинный сплошной блок инструкций.
- Keep documentation synchronized with behavior changes, especially startup, pin/clock ownership, SPI framing, handshake and build variants.
- Distinguish source-confirmed facts, calculated expectations, bench measurements and assumptions. Never present expected clock rates or untested behavior as measured/working.
- Do not claim a build, test, flash or hardware check was performed unless it actually was. Record exact commands and results where available.
- When changing a shared STM32↔SHARC contract, link the matching SHARC source/docs and state what must be changed or verified on the other side.
- Group related changes into a meaningful commit; do not create a commit for every small step.

IR 4096 uses the same FileSystemTask → BulkLink → TSharcTask queue as NAM; no SPI in menu or audio ISR. See [IR browser](docs/ir-browser.md). Preserve legacy raw volume/pan bytes (center 63).

On feature/usb-audio, see [USB stage 1](docs/usb-audio.md). TinyUSB is a vendored device-only subset in src/libusb (MIT, upstream version and local modifications documented there). Compile actual C sources through existing SDK make rules, not include-.c wrappers. C++ firmware must use src/application/usb/tinyusb_sdk.h to resolve SDK libc overloads; use kgp_sdk_libc:: for application memory/string operations. Preserve local compatibility changes when importing upstream; no external submodule. Application adapters remain in src/application/usb. Do not connect codec/I2S or change SHARC audio clocks until the USB-only stage is approved. Preserve ConsoleTask and existing menus. MSC owns DataFlash exclusively, not microSD. Serial, USB Audio and MSC are mutually exclusive until the owner approves a composite redesign; keep CDC notification and explicit audio feedback in the respective profiles. Adaptive + ASRC is a research task in ROADMAP, not approved implementation.
