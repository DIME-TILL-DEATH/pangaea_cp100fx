# HANDOFF — CP100FX STM32

Краткое состояние для продолжения работы. Сначала прочитать [AGENTS.md](AGENTS.md), затем этот файл. Обзор назначения и связи с DSP — в [README.md](README.md).

**Дата состояния:** 2026-12-22  
**Репозиторий/ветка:** DIME-TILL-DEATH/pangaea_cp100fx / test/shrac-standalone-bringup  
**Параметры из src/options.mk:** PANGEA_MINI, FIRMWARE_VER=2.01.08, MODIFICATION=DEV_BOARD, FreeRTOS enabled. Это значения исходников, не подтверждение собранного или прошитого бинарника.

## Назначение STM32 части
STM32 управляет UI, хранением пресетов/настроек, MIDI и файловой системой, а также инициализирует доступную ему периферию, включая AK4621. ADSP-21489 выполняет аудиообработку; его исходники находятся в [cp100fx-SHARC](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC).

## Режим DEV_BOARD: DSP запускается через CCES

Для текущего аппаратного bring-up выбор `MODIFICATION=DEV_BOARD` сам определяет STM32-сценарий. Отдельный STM32-флаг standalone не используется.

- SHARC firmware загружается и запускается непосредственно из CCES через программатор. DSP build использует собственный `CP100FX_STANDALONE_BRINGUP=1`.
- STM32 не загружает SHARC loader image, не сбрасывает DSP, не ожидает READY и не передаёт presets/cabinet/IR/module data.
- STM32 настраивает SPI2 как master только для записи регистров AK4621 через `CODEC_Init()`.
- `TSharcTask` и очередь остаются для совместимости с вызывающим UI/control кодом, но в DEV_BOARD задача принимает и отбрасывает команды без runtime SPI-трафика к DSP.
- PB14 (SHARC CS на DEV_BOARD) удерживается в неактивном HIGH состоянии; STM32 не использует его для транзакций SHARC.
- В `HW_PotInit()` GPIO mask задаётся явно для pinPotCS, чтобы не передавать неинициализированную структуру в GPIO_Init.

Режимы `STEREO` и `MONO` сохраняют штатную последовательность STM32-controlled SHARC boot/data transfer. Выбор варианта устройства делается только через `MODIFICATION` в `src/options.mk`.

## DEV_BOARD PN_EB_V1A pin mapping

The DEV_BOARD pin assignments in `sharc.cc`, `codec.cc` and `gpio.cc` match the supplied PN_EB_V1A schematic:

- SHARC READY PC15, RESET PC0, CS PB14.
- AK4621 PDN PB8, CS PB9.
- SPI2: SCK PB13, MISO PC2, MOSI PC3.
- Encoder: PC4/PC5/PC6.
- I2S3 is a slave; SHARC supplies BICK/LRCK. PC7 (MCLKI net) is kept input/Hi-Z; SHARC MCLK is DAI_P08 through the external XP2 jumper.

The SHARC-side pin map and the required jumper are documented in [cp100fx-SHARC/docs/board-pinout.md](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/blob/test/standalone-bringout/docs/board-pinout.md).

## Codec
`CODEC_Init()` снимает codec power-down и отправляет три 16-bit команды: `0xA103`, `0xA381`, `0xA265`. Точное влияние clock-related полей и фактическую частоту нужно сверять с AK4621 datasheet и измерением, а не выводить только из констант.

## Обычный SHARC boot/SPI путь (STEREO и MONO)
Основная реализация находится в `src/application/periphery/sharc.cc`:
- `SHARC_StartupLoad()` передаёт SHARC loader image, выбранный compile-time mono/stereo и runtime cab configuration;
- `SHARC_LoadAllData()` отправляет preset cabinet/IR buffers и module data, затем marker 100; функция ждёт ready events;
- `DSP_SendParameter()`, `DSP_SendPrimaryData()`, `DSP_SendCab2Data()` обслуживают runtime обновления;
- `TSharcTask` сериализует runtime команды через очередь.

Не менять форматы/порядок этих транзакций отдельно от SHARC parser. Документация SHARC протокола: [docs/sharc-dsp.md](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/blob/dev/docs/sharc-dsp.md).

## Проверки и ограничения
Исходники и документация обновлены под DEV_BOARD. Сборка, прошивка и аппаратные тесты в этой сессии не выполнялись. Поэтому нельзя считать подтверждёнными старт STM32, инициализацию AK4621, clock frequencies или audio pass-through.
