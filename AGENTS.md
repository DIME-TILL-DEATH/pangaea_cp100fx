# Agent instructions — CP100FX STM32

## Start here
1. Read this file.
2. Read [Handoff.md](Handoff.md) for current state, blockers and next task.
3. Read [README.md](README.md) and [docs/README.md](docs/README.md) for project purpose, architecture and build variants.
4. Before changing behavior, inspect the current implementation and its callers. This handoff is not a substitute for source review.

## Handoff

- Handoff describes only the current active task, constraints, blockers and next unfinished step. In dev without an active task keep it short; move durable results to docs and ROADMAP. Replace stale text instead of appending work logs. Do not start tasks autonomously.

## Project boundaries
This repository contains the STM32 firmware for CP100FX. It owns device startup, UI, controls, presets and storage, MIDI, codec setup, and communication with the ADSP-21489 SHARC DSP.

The SHARC firmware is maintained separately:
- [cp100fx-SHARC repository](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC)
- Coordinate changes to the SPI protocol, boot sequence, ready/handshake behavior, audio format and DSP parameters across both repositories.
- Do not silently change one side of a shared protocol. Document both ends and keep implementations compatible.

## Current runtime baseline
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

### Форматирование C/C++ (DIME)

- Источник правил — экспортированный профиль Eclipse CDT [DIME-format.xml](DIME-format.xml) в корне репозитория (profile name DIME). Не подменять его настройками другого форматтера или собственными предположениями. При изменении профиля обновлять файл в репозитории.
- Табуляция и размер отступа 4, продолжение строки — 2 уровня отступа, целевая ширина строки 120. Внутри namespace нет дополнительного отступа. Скобки функций, типов, namespace, блоков, switch и инициализаторов — на следующей строке согласно профилю.
- Нет пробела перед скобкой условия/цикла: `if(condition)`, `for(...)`, `while(...)`, `switch(value)`. После запятых в списках, аргументах, шаблонах и инициализаторах ставить пробел; вокруг бинарных операторов и присваивания — пробелы. Указатель в объявлении: `Type *ptr`. Else и catch — на отдельной строке; не сжимать тело if/guard в одну строку.
- В дополнение к XML вручную разделять логические группы операций внутри методов: подготовка локальных данных, проверки/ранний выход, вычисления или изменение состояния, публикация результата. Не превращать короткий простой метод в искусственные блоки. Профиль сохраняет одну пустую строку.
- В заголовках группировать поля по назначению, отдельно методы и данные, отдельно публичную и внутреннюю часть. Между самостоятельными typedef, struct, enum, class и группами объявлений оставлять пустые строки. Длинные таблицы параметров оформлять читаемыми группами; при необходимости сохранять их ручную раскладку с помощью предусмотренных профилем `@formatter:off` / `@formatter:on`.
- Не менять кодирование, окончания строк, значения, порядок полей/операций или семантику ради оформления. Не форматировать сторонние библиотеки и несвязанный старый код. При отдельной правке стиля проверять отсутствие изменений токенов C/C++ и запускать существующие тесты. Если CDT недоступен, применять правила XML вручную и не заявлять о запуске форматтера или полном совпадении результата с ним.


- Preserve project conventions and avoid unrelated formatting or refactoring.
- Keep documentation synchronized with behavior changes, especially startup, pin/clock ownership, SPI framing, handshake and build variants.
- Distinguish source-confirmed facts, calculated expectations, bench measurements and assumptions. Never present expected clock rates or untested behavior as measured/working.
- Do not claim a build, test, flash or hardware check was performed unless it actually was. Record exact commands and results where available.
- When changing a shared STM32↔SHARC contract, link the matching SHARC source/docs and state what must be changed or verified on the other side.
- Group related changes into a meaningful commit; do not create a commit for every small step.

IR 4096 uses the same FileSystemTask → BulkLink → TSharcTask queue as NAM; no SPI in menu or audio ISR. See [IR browser](docs/ir-browser.md). Preserve legacy raw volume/pan bytes (center 63).

For USB, see [USB stage 1](docs/usb-audio.md). TinyUSB is a vendored device-only subset in src/libusb (MIT, upstream version and local modifications documented there). Compile actual C sources through existing SDK make rules, not include-.c wrappers. C++ firmware must use src/application/usb/tinyusb_sdk.h to resolve SDK libc overloads; use kgp_sdk_libc:: for application memory/string operations. Preserve local compatibility changes when importing upstream; no external submodule. Application adapters remain in src/application/usb. Do not connect codec/I2S or change SHARC audio clocks until the USB-only stage is approved. Preserve ConsoleTask and existing menus. MSC owns DataFlash exclusively, not microSD. Serial, USB Audio and MSC are mutually exclusive until the owner approves a composite redesign; keep CDC notification and explicit audio feedback in the respective profiles. Adaptive + ASRC is a research task in ROADMAP, not approved implementation.

CabBrowser: сохранять исходную раскладку, прокрутку длинных имён и общий display API. Не добавлять промежуточные надписи или перерисовки без запроса владельца; приоритет — функциональность передачи.

## Runtime architecture

See [control-architecture.md](docs/control-architecture.md) for the current model, preset configuration and browser contracts; [DSP3](docs/spi-control.md) for the paired ABI.

- STM32 owns desired state. Keep module-owned parameter schemas separate from instance values, catalogue lookup, preset configuration and transport. Use ParameterRef with expectedType, common setters and existing queues; do not make a second desired-state model.
- A2-Full EQ1 → FX1 → NAM → Gate → IR → EQ2 → FX2 → RV (reserved). Raw ADC L sidechain; Resonance Filter only FX1. Preserve existing screen layout and configuration-driven FX menus. Pre/post only CLASSIC. STEREO legacy backend is temporary; don't bind the public DSP API to board macros.
- Keep FileSystemTask/storage independent of UI; directory filters and cursor have no knowledge of consumers. BrowserFooter owns display formatting. Only TSharcTask accesses SPI.
- No new storage format, profile switching, remote commands or physical USB audio without owner-approved design. [ROADMAP](ROADMAP.md) and [persistent storage design](docs/preset-persistent-storage-design.md) describe remaining work.
