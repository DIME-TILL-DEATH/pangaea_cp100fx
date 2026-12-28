# Двунаправленное управление DSP на DEV_BOARD и MONO

Парные ветки `dev` STM32 и [SHARC](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/tree/dev) используют общий [SPI v1](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/blob/dev/docs/spi-control-v1.md). 28.12.2026 владелец подтвердил успешный этап DEV_BOARD после устранения сбоя первого INFO/READY handshake. Отдельные измерения, точный SHA локально проверенного образа и проверка MONO не предоставлены.

## Подготовка образа

В CCES выбрать **Release** и нужную плату. После Clean и Build взять свежий `sharc-cces/Release/cp100fx_sharc.ldr`. В [.cproject](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/blob/dev/sharc-cces/.cproject) Release вызывает `elfloader -bspi -fbinary -HostWidth8` после линковки, по умолчанию использует внутреннюю SRAM и запускается без запечённой модели. Конфигурация SDRAM выполняет разрушающий тест внешней памяти DEV_BOARD через JTAG. Для неё шаг формирования LDR отсутствует. Один Release-образ для своей платы обслуживает и оригинальный NAM, и готовый N2P1.

Владелец добавляет бинарные образы ADSP-21489 для **SPI Master Boot** в `src/application/`. Оба файла могут храниться одновременно. [Выбор образа](../src/application/periphery/dsp_image.h) зависит только от MODIFICATION. DEV_BOARD также определяет `__MONO_MOD__`, поэтому проверяется первым.

| MODIFICATION | Файл LDR | SHARC | CLKIN и BICK | RESET / READY / CS | PDN / CS кодека |
|---|---|---|---|---|---|
| DEV_BOARD | `Pangaea_CP100FX_NAM_DEV.ldr` | DEV_BOARD | 25 МГц, DAI_P06 | PC0 / PC15 / PB14 | PB8 / PB9 |
| MONO | `Pangaea_CP100FX_NAM_MONO.ldr` | MONO_MODEL | 24,576 МГц, DAI_P05 | PA0 / PB9 / PA1 | PA10 / PC7 |
| STEREO | `Pangaea_CP100FX_stereo.ldr` | прежний образ | штатные | PA0 / PB9 / PA1 | PA10 / PC7 |

При смене платы выполнить чистую сборку с соседним SDK_embedded. `sh tests/dsp/test_image.sh` сверяет ожидаемые символы начала и конца для трёх конфигураций на хосте без LDR. В итоговой MAP проверить длину выбранного образа и отсутствие других образов в загружаемых секциях.

Для DEV_BOARD соединить XP2-43 и XP2-30 (MCLK). На листе 1 PN_EB_V1A через RN15/RN16 и на листе 1 PN_FX_V2B_Mod01 через RN14D SPI2 выходит на DPI_P01 MOSI (PC3), P02 MISO (PC2), P03 SCK (PB13), P05 CS. READY выведен с DAI_P07. [Сторона SHARC](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/blob/dev/docs/sharc-dsp.md).

## Холодный старт без пресетов

1. До инициализации дисплея и памяти STM32 удерживает RESET_DSP и PDN в нуле. На обеих схемах BOOT_CFG[2:0] = 001. При загрузке SHARC управляет SCK и CS. STM32 оставляет CS входом с подтяжкой. SPI2 работает ведомым, mode 3, 8 бит LSB first. [Загрузчик](../src/application/periphery/dsp_boot.h) подготавливает ноль, снимает RESET_DSP, выдаёт ещё три нуля на время команды и адреса, затем байты LDR без перестановки. При исчезновении тактов ожидание ограничено. Успех определяется по READY и INFO.
2. После 64 аудиоблоков SHARC готовит SPIA и опускает READY. [TSharcTask](../src/application/tasks/sharc_task.cc) после минимум 6 мс устойчивого нуля читает INFO (`80 00`, ответ DSP1) и пишет MASTER.PARAMS (`01 7F 7F 7F`). На старте оба уровня 127 независимо от system.pan. Пресеты не загружаются. UI использует локальные значения по умолчанию.
3. [Драйвер AK4621](../src/application/periphery/codec.cc) после минимум 6 мс поднимает PDN, ещё через минимум 100 мс пишет A264 и A103 (A102 при mute), спустя минимум 15 мс пишет A301. Во время настройки кодека CS DSP неактивен. Команды SPI в этом документе используют обозначения DEV_BOARD из таблицы.

## Диагностика холодного старта DEV_BOARD

После существующего барьера задач UI ждёт результат TSharcTask на отдельном бите того же EventGroup (0x200, не входит в маску 0x1FF). Главное меню открывается только после LDR без таймаута, READY, INFO=DSP1, записи MASTER.PARAMS, завершения CODEC_Service и первого LOAD. Таймаут ожидания подключения — 1000 мс с момента запуска транспорта; UI имеет независимый предел 2000 мс на случай зависания задачи. Первая ошибка холодного старта остаётся на экране до перезапуска STM32, даже если последующий reconnect успешен. UI продолжает вычитывать очередь без обработки команд меню. Остальные задачи и существующий reconnect не меняются.

При обычной сборке DEV_BOARD диагностика постоянно включена: экран показывает LDR: OK/ERROR, стадию отказа, первую причину кадра (begin/header/READY HIGH/body/release/READY LOW), если применимо, и счётчик LDR (восемь hex цифр queued/size, без четырёх dummy bytes). Queued означает запись в DR, а не подтверждение последнего байта. LDR final timeout означает отсутствие TXE/BSY idle; возможен также непрочитанный хвост образа. LDR: OK не доказывает запуск DSP: его подтверждают READY, INFO и LOAD. CODEC_Service подтверждает программную последовательность записи, не аналоговый звук.

Отдельного debug-режима нет. MONO/STEREO сохраняют прежний запуск. При успешном старте обычное меню, без дополнительной задержки. После успешного холодного старта горячая замена DXE работает как прежде.

## Замена DXE без перезапуска STM32

Остановить SHARC в CCES (Halt Processor), загрузить совместимый DXE для той же платы, выполнить Run/Resume. STM32 не повторяет RESET и LDR. При высоком READY вне кадра или ошибке связи STM32 сбрасывает кодек и повторяет подключение с последними запрошенными уровнями и mute. После ошибки пауза до повтора 50 мс. Простой halt при низком READY обнаруживается при следующем обмене. Программный опрос не гарантирует отсутствия щелчков при потере тактов. Для звука DXE должен поддерживать READY и SPI v1. Физический сброс SHARC без загрузки DXE снова требует источника LDR.

## Кнопки DEV_BOARD

[Контракт управления](control-architecture.md) описывает общий ввод и события UI. Лист 1 PN_EB_V1A показывает четыре контакта на землю с подтяжкой 10 кОм. [Карта](../src/application/periphery/panel/layout.h) задаёт по одной функции на кнопку. Опрос каждые 5 мс, фильтр дребезга 20 мс на каждом входе. Одно событие при нажатии, без повтора и ожидания отпускания.

| Контакт | Вход | Событие |
|---|---|---|
| SB2 / BUT1 | PA0 | Не используется (не работает на стенде) |
| SB3 / BUT2 | PA1 | Не используется |
| SB4 / BUT3 | PA2 | Down |
| SB5 / BUT4 | PA3 | Up |
| S1 / ENC_BUT | PC6 | Нажатие энкодера |

Вращение использует PC4/PC5. SB6 аппаратно сбрасывает SHARC, SB8/SB9 подключены к DAI_P16/P3. USART2 и DMA клавиатуры на DEV_BOARD отключены. F_SEL флеш-памяти на PA4. На схеме указана AT45DB641, драйвер рассчитан на AT45DB321. Проверить маркировку, размер страницы и адресацию. При ошибке монтирования DEV_BOARD использует настройки в ОЗУ без автоформатирования.

На MONO сохранён опрос двух 74HC165 платы FXS(INDICATOR)_V3B по PA3 BUTTONS, PA4 BCLOCK, PC4 LOAD. PA2 остаётся F_SEL. На стенде проверить каждую кнопку, отсутствие событий при доступе к флеш-памяти, вращение с одновременным нажатием и отсутствие ложных CS.

## Слои и порядок обмена

- [bus.cc](../src/application/dsp_control/bus.cc) сохраняет настройки SPI2 кодека, выбирает mode 3, 8 бит MSB first, APB1/16 (2,625 МГц при 42 МГц). При PB14=0 передаёт заголовок, останавливает SCK до PC15=1, после тела ждёт BSY=0, поднимает PB14, ждёт PC15=0 и восстанавливает режим кодека. Оба фронта READY (EXTI15 на DEV_BOARD, EXTI9 на MONO) будят задачу через семафор. Каждое ожидание уровня ограничено 5 тиками при 1 кГц. Это предел для ошибки. В исправном обмене задержка определяется работой DSP и планировщика.
- [frame.cc](../src/application/dsp_control/frame.cc) проверяет размер по [wire.h](../src/application/dsp_control/wire.h). Первый октет содержит R в бите 7 и номер модуля, второй задаёт параметр. Числа LE, длина и CRC для коротких кадров отсутствуют. При чтении MOSI выдаёт FF, недопустимое значение громкости. Неполные ответы отбрасываются. Возврат PC15 в 0 означает готовность к новой операции. Автоматического чтения MASTER нет. Поле session.sent отражает последнюю отправленную пару.
- На DEV_BOARD и MONO TSharcTask (приоритет 0) создаёт очереди и участвует в xEventGroupSync с отдельным битом 0x100. Общая маска 0x1FF, на STEREO остаётся 0xFF. После барьера serviceConnection обслуживает READY, подключение и телеметрию через [session.cc](../src/application/dsp_control/session.cc). При отсутствии команд ожидание ограничено тремя тиками при 1 кГц. dispatch выполняет одну полученную команду записи или общего пакетного транспорта NAM/IR. После старта [telemetry.cc](../src/application/dsp_control/telemetry.cc) читает LOAD каждые 170 мс, FAULTS раз в секунду, выбранный индикатор каждые 40 мс. LOAD уже содержит бюджет, отдельная команда BUDGET доступна для диагностики.

## Реализованные кадры

Заголовки в hex. Адрес 00 зарезервирован для SYS.

| Заголовок | Тело в октетах | Смысл |
|---|---:|---|
| 80 00 | 4 | ASCII DSP1 |
| 80 10 | 4 | Бюджет на аудиоблок в тактах |
| 80 11 / 80 12 | 32 | LOAD / FAULTS, по 8 полей u32 LE |
| 80 20…25 | 8 | Номер точки, флаги, номер окна u16, два пика u16 |
| 01 00 / 01 01 | 1 | MASTER / EXPRESSION, 0…127 |
| 01 7F | 2 | Оба значения одной записью. Чтение MASTER использует 81 вместо 01 |
| 02 F0 / 02 F1 | 9 / 102 | NAM BEGIN / DATA по 96 октетов |
| 02 F2 / 02 F3 / 02 F5 | 4 | COMMIT / ABORT / ACTIVATE |
| 82 F4 | 12 | STATUS после команды и при ожидании результата. Все кадры NAM включают CRC16 |

[DisplayTask](../src/application/tasks/display_task.cc) сопоставляет точки 0…5 с OUT, IN, PREAMP, AMP, CAB1, CAB2. Пики снимаются до цепочки и после выходного усиления за 64 блока. Остальные точки до подключения соответствующих модулей возвращают VALID=0. Повторные окна и сообщения от предыдущей точки игнорируются. При выключенной индикации и для LED/LFO запросов уровней нет. В этом режиме I²S ISR больше не вызывает VolIndRoutine.

## Проверка

28.12.2026: владелец подтвердил работу этапа после исправления SPIA. Предшествовавшая ошибка `DSP INFO error / READY HIGH timeout` была обнаружена и при холодном старте, и при отладке; экран показывал 000053E8/000053E8. Это результат стенда со слов владельца, не новый автоматизированный тест. Остальные проверки ниже — программа расширенной приёмки.

- Запустить `sh tests/dsp/run.sh` рядом с cp100fx-SHARC или передать SHARC_SOURCE с путём до sharc-cces/source. Скрипт сравнивает wire.h, связывает обе реализации через модель шины и отдельно проверяет STM32 SPI2 на модели регистров. `sh tests/codec/run.sh` проверяет драйвер кодека.
- На плате проверить холодный старт, загрузку нового DXE при работающем MCU, PC15/PB14/SCK/MOSI/MISO, отсутствие импульсов PB8 и активации PB9 во время кадров DSP. Сверить первый байт DSP1 и отсутствие кадров 81 7F. Проверить полную и прерванную запись по регистрам SHARC. Проверить восстановление при потере READY.
- В TSharcTask::Code наблюдать `session`, `session.telemetry.load` и `session.telemetry.faults`. sessions растёт при каждом запуске кодека, online устанавливается после LOAD. Значения телеметрии при online=false устарели. faults содержит sequence, handler_over_budget, over_budget, late_entry, repeated_half, rx_reused, tx_active_after_pack и mode1_failures. Для средней и пиковой нагрузки делить average и peak на ненулевой budget и умножать на 100. Проверить stereo IN/OUT раздельным сигналом по каналам. Измерить задержку от ручки до изменения DSP под нагрузкой, проверить счётчики ошибок и пропуски аудиоблоков.

[Первый тест NAM](nam-browser.md) использует A2-Full N2P1. IR 4096 теперь передаётся по этому же транспорту: [IR browser](ir-browser.md).

### IR extension

Module 03: volume 00, pan 01, enable 02 (U8). BEGIN/DATA/COMMIT/ABORT/STATUS/ACTIVATE use common bulk geometry and CRC16; IR image is 12288 octets PCM24 LE including zero padding, 128 DATA chunks. STATUS read 83 F4. The typed Session remembers requested scalar settings; file reload is explicit. See [IR browser](ir-browser.md).

A2FullModulesMenu uses existing UI_TASK/TIM4 and refresh() to render the DSP audio load from SYS.LOAD about every 800 ms, only when changed. NAM enable: write 02 00, one byte 0/1; no CRC on scalar write. Select NAM or IR in the modules menu with the encoder. See [control architecture](control-architecture.md#меню-a2-full).

Gate module (04): 00 enable, 01 threshold, 02 attack, 03 decay; each one U8. Existing legacy GateDesc and ng_* commands are translated at TSharcTask's legacy address overload. On A2FullModulesMenu select GT, press Down for the existing gate parameter editor, click encoder for enable. Gate settings replay after reconnect; no global gate changes. SHARC detector sees raw ADC, applies gain after NAM before IR.
