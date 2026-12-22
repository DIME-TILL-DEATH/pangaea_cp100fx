# HANDOFF — CP100FX STM32

Краткое состояние для продолжения работы. Сначала прочитать [AGENTS.md](AGENTS.md), затем этот файл. Обзор назначения и связи с DSP — в [README.md](README.md).

**Дата состояния:** 2026-12-22  
**Репозиторий/ветка:** DIME-TILL-DEATH/pangaea_cp100fx / test/shrac-standalone-bringup  
**Параметры из src/options.mk:** PANGEA_MINI, FIRMWARE_VER=2.01.07, MODIFICATION=STEREO, FreeRTOS enabled. В этой ветке включён compile-time режим standalone SHARC bring-up. Это значения исходников, не подтверждение собранного или прошитого бинарника.

## Назначение STM32 части
STM32 — управляющий процессор CP100FX. В обычном режиме он запускает устройство, обслуживает UI, хранение пресетов/настроек, MIDI и файловую систему, инициализирует AK4621 и загружает/контролирует SHARC DSP.

ADSP-21489 выполняет аудиообработку. Его исходники и отдельный handoff находятся в [cp100fx-SHARC](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC).

## Текущий режим: standalone SHARC hardware bring-up

В `src/options.mk` задано `CP100FX_SHARC_STANDALONE_BRINGUP=1`, которое передаётся компилятору как `CP100FX_SHARC_STANDALONE_BRINGUP`.

При включённом макросе `main.cc`:
- настраивает общую SPI2-шину в master-режим для команд управления AK4621, но пропускает `SHARC_StartupLoad()` — STM32 не сбрасывает DSP и не передаёт ему loader image;
- выполняет `CODEC_Start()` — настройка AK4621 остаётся активной;
- пропускает `SHARC_LoadAllData()` — не загружает presets/cabinet/IR/module data и не ждёт PB9 ready handshake;
- оставляет `TSharcTask` и его очередь для совместимости с существующими UI/control callers, но в standalone-режиме задача только принимает и отбрасывает команды; runtime SPI-трафик к DSP не выполняется.

Инициализация остальных STM32 периферий и обычных задач приложения сохранена. SPI2 остаётся настроенной, поскольку этот же интерфейс используется функцией `CODEC_Send()` для записи регистров AK4621; отдельная SHARC-загрузка при этом не выполняется. SHARC должен быть предварительно запрограммирован отдельно, например через JTAG-программатор; эта сборка STM32 не загружает SHARC firmware. Режим предназначен для проверки запуска железа вместе с текущим standalone firmware SHARC.

Чтобы вернуть обычный STM32→SHARC boot/SPI путь, установить `CP100FX_SHARC_STANDALONE_BRINGUP=0` в `src/options.mk` и пересобрать прошивку.

## Codec
В `src/application/periphery/codec.cc` функция `CODEC_Start()` снимает codec power-down и отправляет три 16-bit команды: `0xA103`, `0xA381`, `0xA265`. Точное влияние clock-related полей и фактическую частоту нужно сверять с AK4621 datasheet и измерением, а не выводить только из констант.

## Обычный SHARC boot/SPI путь (режим макроса выключен)
Основная реализация находится в `src/application/periphery/sharc.cc`:
- `SHARC_StartupLoad()` передаёт SHARC loader image, выбранный compile-time mono/stereo и runtime cab configuration;
- `SHARC_LoadAllData()` отправляет сохранённые preset cabinet/IR buffers и module data, затем marker 100; функция ждёт PB9 falling-edge ready events;
- `DSP_SendParameter()`, `DSP_SendPrimaryData()`, `DSP_SendCab2Data()` обслуживают runtime обновления;
- `TSharcTask` в `src/application/tasks/sharc_task.cc` сериализует runtime команды через очередь.

Не менять форматы/порядок этих транзакций отдельно от SHARC parser. Документация SHARC протокола: [docs/sharc-dsp.md](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/blob/dev/docs/sharc-dsp.md).

## Связь с текущим SHARC standalone bring-up
SHARC `dev` запускает аудио clocks и SPORT/DMA без штатного SPI runtime handshake; ready не генерируется. Включённый здесь STM32 standalone режим намеренно не обращается к этому handshake и не пытается загружать данные в DSP.

## Проверки и ограничения
В этой сессии изменены исходники и документация, но сборка, прошивка и аппаратные тесты не выполнялись. Поэтому нельзя считать подтверждёнными старт STM32, инициализацию AK4621, clock frequencies или audio pass-through. Перед стендовым тестом проверить build scripts/toolchain и зафиксировать реальные измерения.
