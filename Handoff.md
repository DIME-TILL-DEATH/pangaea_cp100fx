# HANDOFF — CP100FX STM32

Краткий постоянный контекст проекта. Инженерные правила: [AGENTS.md](AGENTS.md). Назначение и сборка: [README.md](README.md). План развития: [ROADMAP.md](ROADMAP.md).

**Репозиторий:** [pangaea_cp100fx](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx)  
**Связанный SHARC репозиторий:** [cp100fx-SHARC](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC)  
**Основная интеграционная ветка:** `dev`

## Диагностика холодного старта DEV_BOARD

После сообщения владельца об отсутствии звука при рабочем меню UI ждёт успешного запуска DSP и первого LOAD. При первой ошибке показывает её до перезапуска вместо главного меню. Подробности LDR и handshake включены через DSP_BOOT_DEBUG=1, с 0 остаётся релизный экран ошибки. См. [dsp-control.md](docs/dsp-control.md). Проверить на стенде, в том числе с ошибочным/устаревшим LDR и при корректном холодном старте. SHARC и wire.h не изменены.

## Запуск STM32 и вход в NAM

Владелец подтвердил запуск DEV_BOARD после возврата приоритета SharcTask к 0 в 5a45927. Причина прежнего HardFault не установлена. В следующей сборке проверить общий старт девяти задач и [вход в NAM](docs/nam-browser.md) по SB5 после поворота энкодера. На хосте проверены последовательная обработка 32 записей, маска и порядок вызова синхронизации с подменой RTOS. На плате новый барьер ещё не проверен.

## Оригинальные .nam и сравнение времени

[Парсер C++11](docs/nam-json.md) в src/application/json проверен на хосте через sh tests/json/run.sh, в том числе с ASan и UBSan. Эталонные синтетические Full и Lite из WaveNet и SlimmableContainer совпали побайтно по float32. На DEV_BOARD и MONO поддержаны .nam, .n2p1 и .bin. STM32 формирует N2P1 на лету из A2-Full, на хосте проверены все байты. После загрузки сравнить Prep, Send, DSP и All в мс. Использовать Release LDR для своей платы. SPI и SHARC не менялись. Проверка реальных профилей, strtod, стека и heap STM32 впереди.

## Выбор NAM на приборе

На DEV_BOARD временно SB5, на MONO Down из главного меню открывает [NAM вместо Modules](docs/nam-browser.md). Вращение выбирает имя в /NAM, нажатие загружает A2-Full N2P1. Master работает через прежние accessors. Загрузка идёт из TFileSystemTask через TSharcTask, повторного выбора после сброса SHARC автоматически нет. На STEREO изменений в меню нет.

Парные тесты на хосте проверяют загрузку двух образов, обработку ошибок, сохранение громкости и переходы меню с подменой периферии. На плате проверить сборку с SDK_embedded и новыми LDR, запас стека и heap, извлечение карты, смену профилей и отзывчивость Master. Не переносить результаты старых тестов звука на эту пару.

## Назначение

STM32F405 управляет UI, хранением пресетов/настроек, MIDI, файловой системой и периферией устройства. Он также инициализирует AK4621. ADSP-21489 SHARC выполняет аудиообработку; его исходники и протокол находятся в отдельном SHARC репозитории.

## Аппаратная база DEV_BOARD PN_EB_V1A

Выбор STM32 варианта задаётся `MODIFICATION=DEV_BOARD` в `src/options.mk`.

- SHARC READY: PC15; RESET: PC0; SHARC CS: PB14.
- AK4621 PDN: PB8; AK4621 CS: PB9.
- SPI2: SCK PB13, MISO PC2, MOSI PC3; для AK4621 используется запись по MOSI/SCK, MISO не используется.
- Encoder: PC4/PC5/button PC6. На DEV_BOARD исключены выходы клавиатуры и LED на PC4/PC5 и управление LED через PB14. Проверить энкодер и отсутствие ложных CS при переключении FX.
- I2S3 настроен slave: SHARC предоставляет BICK/LRCK.
- PC7 (MCLKI net) остаётся input/Hi-Z; MCLK приходит с SHARC DAI_P08 через jumper XP2 pin 43 ↔ pin 30.

Полная SHARC/DEV_BOARD распиновка: [board-pinout.md](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/blob/feature/dsp-module-framework/docs/board-pinout.md).

## Режимы работы

### DEV_BOARD и MONO

[Загрузка и кнопки](docs/dsp-control.md) в `feature/dsp-spi-control`, SHARC `feature/dsp-module-framework`. Владелец добавляет в `src/application/` образ `Pangaea_CP100FX_NAM_DEV.ldr` для DEV_BOARD и `Pangaea_CP100FX_NAM_MONO.ldr` для MONO. При старте STM32 единожды загружает его, дожидается READY, проверяет INFO и пишет MASTER.PARAMS 127/127 без чтения. Пресеты не загружаются. При замене DXE через CCES восстанавливаются последние уровни и mute. Для MONO READY=PB9, RESET=PA0, CS=PA1, PDN=PA10, CS кодека=PC7.

На DEV_BOARD SB2…SB5 читаются напрямую с PA0…PA3, PC6 опрашивается независимо от вращения, F_SEL перенесён на PA4. При ошибке монтирования автосоздание ФС отключено для этой платы. Сверить установленную микросхему с AT45DB641 на схеме. MONO сохраняет ввод через USART2/DMA.

Проверки `sh tests/dsp/run.sh` и `sh tests/codec/run.sh` прошли на хосте. Сборка `make -C src` заблокирована отсутствием SDK_embedded. Реальный LDR, CCES, SPI, кнопки и звук новой версии на стенде ещё не проверены. Владелец ранее подтвердил звук отдельной сборки DEV_BOARD.

### STEREO

Сохраняет Pangaea_CP100FX_stereo.ldr, исходную последовательность и протокол.

## AK4621

Для DEV_BOARD инициализация в `src/application/periphery/codec.cc`:
- CODEC_Init удерживает PDN в нуле, TSharcTask вызывает DspControl::Session::service и через неё CODEC_Service. При потере READY вне кадра запуск повторяется после восстановления уровня. Проверить на стенде с согласованным SHARC, см. [README](README.md).
- управляет PDN через PB8 и CS через PB9;
- использует SPI2 PB13/PC3 (AF5), 16-bit MSB-first transmit-only;
- настраивает clock/interface register до снятия ADC/DAC reset;
- затем снимает reset и выдерживает ADC startup interval;
- использует I2S, normal-speed mode и 512fs MCLK selection для DEV_BOARD clock plan.

Не менять register values или порядок инициализации без сверки с актуальным AK4621 datasheet.

## Связь с SHARC

Не менять протокол, pin/clock ownership, READY handshake или framing отдельно от SHARC реализации. Разделять общую логику DEV_BOARD/MONO, физические выводы и старый протокол STEREO.

Ветка feature/dsp-spi-control с парной SHARC feature/dsp-module-framework. Контракт в src/application/dsp_control/wire.h. MASTER и EXPRESSION управляются через имеющиеся вызовы UI, LOAD доступен в session.telemetry.load в TSharcTask::Code. Выбрана одна из шести точек индикации, реальными данными обеспечены IN и OUT. Для NAM используется отдельная блочная операция.

Ключевые исходники:
- `src/application/main.cc` — startup.
- `src/application/periphery/sharc.cc` — SHARC control, board pins и SPI.
- `src/application/periphery/codec.cc` — AK4621 init.
- `src/application/periphery/gpio.cc` — GPIO/AF mapping.
- `src/application/periphery/serial.cc` — I2S3 setup.
- `src/application/tasks/sharc_task.cc` — runtime command queue.

## Контракт ввода и управления

[Панель, USB Serial, MIDI и DSP](docs/control-architecture.md). DEV_BOARD использует Up, Down, Master и System по нажатию. Все платы используют TUserInputState и общие события. Опрос и фильтр в periphery/panel и input, TIOTask не разбирает GPIO или DMA. Проверить на стенде направление энкодера, одновременные нажатия и длительность FS.

Общий setter в accessors/parameter_setter. В парной сборке TSharcTask принимает типизированные LEVEL и EXPRESSION, остальные legacy-команды возвращают Unsupported. Проверены на хосте разбор строк TTranslator, регистрация обработчиков Console, изменение через дескриптор, очередь и её переполнение, повторное подключение и парный обмен до SHARC. Реальные USB CDC, MIDI и планирование FreeRTOS требуют стенда. Для новых параметров согласовать карту и диапазоны с SHARC.

## Проект следующего этапа

[План STM32](docs/dsp-control.md) на `feature/dsp-spi-control`, парная ветка SHARC `feature/dsp-module-framework`. Единая поставка, один runtime, управление и уровни по SPI. Короткие команды без CRC, CRC для блочной загрузки. Для первого теста используется N2P1. Текущий режим DEV_BOARD сохранён. Перед изменением I²S проверить зависимости тюнера и Tap Tempo.

## Инженерные правила

- Не смешивать DEV_BOARD и MONO/STEREO mappings.
- Различать source facts, calculated values и hardware results reported by owner.
- Не заявлять build/flash/test, если они не выполнялись.
- При изменении shared STM32↔SHARC contract синхронизировать оба репозитория.
- Группировать связанные изменения в содержательные коммиты.
