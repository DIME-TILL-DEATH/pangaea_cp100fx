# Контракт управления CP100FX

Действует для STM32 в `dev` и [парной ветки SHARC](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/tree/dev). Подключение плат, LDR, кадры и стендовые проверки описаны в [dsp-control.md](dsp-control.md).

## Один параметр для прибора и приложения

Владелец редактируемого значения — модель STM32. Для каждого публичного параметра использовать один дескриптор и один setter в [accessors](../src/application/accessors). Дескриптор связывает поле модели, имя команды Console, подпись, обработчик и адрес параметра. Setter проверяет диапазон до сужения типа, применяет значение, выполняет нужные побочные действия и публикует принятое значение. Сохранение зависит от назначения параметра. Временное положение педали не изменяет постоянный MASTER.

| Источник | Путь до setter |
|---|---|
| Панель | Драйвер → TIOTask → событие TUITask → меню → BaseParam::setData → apply_descriptor → setterHandler. Меню уже работает в задаче UI |
| USB Serial | В режиме Audio + Serial адаптер TinyUSB устанавливает cdc_io через ConsoleTask->SetIo. CDC OUT → очередь RX → RxSend → TConsoleTask → TTranslator::Process → AddAccessorHandler по имени → UITask->setParam |
| MIDI | USART1 → TMidiTask → TControllersTask → Controller::SetData. Назначение CC/Note определяет диапазон и setter → UITask->setParam. Выбор пресета Program Change имеет собственный обработчик |
| Педаль | ADC → EXPR_Routine → UITask->setParam для EXPRESSION либо контроллер для назначенного параметра |

`UI_SET_PARAMETER` вызывает setter в TUITask и обновляет текущее меню. Локальный редактор рисует изменение сам. Одна операция вызывает setter один раз. В обработчиках прерываний исключены запись SPI, вывод Console и сохранение EEPROM. В [parameter_setter.cc](../src/application/accessors/parameter_setter.cc) находятся применение дескриптора и обычный байтовый setter. В console_helpers остаются операции Console. Не вызывать из меню драйвер DSP, не разбирать LE в UI, не вызывать setter повторно для отправки уведомления.

### USB Serial в обе стороны

Приложение передаёт ASCII-команду с hex-значением и CR, например `vl_ms 2d\r`. В ответ на изменение с любого из доступных источников setter вызывает `console_printf`. Далее TConsoleTask и TTranslator выводят через прежний Console I/O API в TX ring → TinyUSB CDC IN. Для скаляра u8 сообщение имеет вид `vl_ms\r2d\n`, для u16 используется четыре hex-цифры. Входящая строка и исходящее уведомление имеют разное разделение полей. Приложение обновляет виджет без обратной отправки того же события.

Пример с тремя источниками — порог гейта. Дескриптор GateDesc.threshold, команда `ng_th` и MIDI GateThresh вызывают gate_threshold_setter. Значение 42 даёт `ng_th\r2a\n` независимо от источника. У MASTER есть энкодер и `vl_ms`. Отдельного назначения MIDI MASTER сейчас нет. У временных EXPRESSION и wah нет отдельных команд Console. Не придумывать новые имена без согласования с приложением.

Уведомление отражает модель прибора. Оно не подтверждает применение на SHARC. Поддержка конкретного эффекта на DSP проверяется отдельно. Перед сужением значения Console проверяет hex-слова в диапазоне 0…FFFF. Для индексированных команд старшее слово содержит индекс. Отправка без аргумента у обработчиков setter исторически означает передачу нуля. Не использовать её для запроса текущего значения. Снимок при подключении, восстановление потерянных сообщений и гарантированная доставка через очереди UI/CDC этим этапом не вводятся.

## Панель

| Плата | Панель | Энкодер |
|---|---|---|
| DEV_BOARD, PN_EB_V1A, лист 1 | SB2…SB5 замыкают PA0…PA3 на землю. PA4 выбирает DataFlash | PC4/PC5, кнопка PC6 |
| MONO, PN_FX_V2B_Mod01 и FXS(INDICATOR)_V3B, листы 1 | Два 74HC165D, семь BUT и три FS. PA3 BUTTONS, PA4 BCLOCK, PC4 LOAD | По схеме PC14 A, PC13 B, кнопка PC15 |
| STEREO, PN_FXS_V3A, лист 1 | На разъёме те же BUTTONS, BCLOCK, LOAD. Прошивка использует общую с MONO карту из семи клавиш и трёх FS | По схеме PC14 A, PC13 B, кнопка PC15 |

У DEV_BOARD четыре кнопки панели непосредственно доступны STM32. Нажатие энкодера считается отдельно. SB6 аппаратно сбрасывает DSP, SB8 и SB9 подключены к DAI_P16 и DAI_P3 SHARC. Для STEREO сверены основная плата и исходники, отдельная плата индикации STEREO здесь не проверялась. В [gpio.cc](../src/application/periphery/gpio.cc) имена фаз энкодера серийных плат обратны подписям на схемах. Сохранить выбор рабочего фронта до проверки направления на стенде.

| Файл в src/application | Ответственность |
|---|---|
| [periphery/panel/layout.h](../src/application/periphery/panel/layout.h) | Контакты → логические клавиши. На DEV_BOARD SB4/PA2 даёт Down, SB5/PA3 — Up; SB2 и SB3 не участвуют. Карта MONO/STEREO не изменена |
| [periphery/panel/shift_register.cc](../src/application/periphery/panel/shift_register.cc) | USART2 и DMA для MONO/STEREO. Прерывание фиксирует слово, запускает следующий перенос. Задача забирает последнее завершённое слово один раз |
| [periphery/panel/panel.cc](../src/application/periphery/panel/panel.cc) | init, readState, readStep и encoderIrq. Вращение по спаду с фильтром TIM9, очередь 16 шагов. Кнопка энкодера опрашивается независимо |
| [input/user_input.h](../src/application/input/user_input.h) | TUserInputState.pressed задаёт активные контакты, fresh показывает обновлённые входы. Пропущенный кадр DMA не равен отпусканию. Controls фильтрует каждый контакт и измеряет длительность отдельно для каждого FS |
| [input/events.h](../src/application/input/events.h) | Общие TKeysEvents, TEncoderEvents и TFswEvents. Назначение действия в текущем меню остаётся в UI |
| [tasks/io_task.cc](../src/application/tasks/io_task.cc) | После барьера запускает панель и ADC, каждые 5 мс обрабатывает ввод и очередь шагов. Каждые 10 мс обновляет FX LED по именованным полям пресета независимо от DMA |

Нажатие выдаёт одно событие после стабилизации, без ожидания отпускания и альтернативного назначения при удержании. Интервал фильтра для GPIO и кнопки энкодера 20 мс, для 74HC165 — 50 мс. Только ножные переключатели используют длительность. Single срабатывает на нажатии, Double различает короткое отпускание и удержание. Порог FSW_SPEED пересчитан в миллисекунды из прежних настроек TIM3 при 84 МГц. Это расчёт, фактическое время зависит от планировщика и частоты опроса.

## Запись DSP и телеметрия

- В [TSharcTask](../src/application/tasks/sharc_task.h) применять `setParameter(WireModule module, uint8_t parameter, uint8_t value)` или вариант с `uint16_t value`. Литерал приводить к типу значения. Для UI и индексированных команд Console сохраняется uint32_t. Упаковка индекса и значения в аргумент setter не задаёт размер SPI. Float используется в расчётах контроллеров. Для известных коротких записей достаточно u8 и u16, например уровень и время задержки в мс.
- [wire.h](../src/application/dsp_control/wire.h) одинаков на обоих процессорах. SYS=0 содержит INFO, статистику и индикаторы, MASTER=1 содержит LEVEL=0 и EXPRESSION=1, NAM=2 принимает A2-Full через [блочную операцию](nam-browser.md) с отдельной очередью ответа. Передача файла не проходит через скалярный setter. Единственный владелец SPI — TSharcTask. Идентификаторы подлежат аудиту. Для включаемых модулей планируется ENABLE=0 в составе модуля и PARAMS=0x7f для всей пачки вместе с enabled.
- [parameters.cc](../src/application/dsp_control/parameters.cc) обслуживает только реализованные записи. LEVEL и EXPRESSION принимают u8 в диапазоне 0…127. MASTER.PARAMS — атомарная пара двух u8. Попытка записать её как u16 отклоняется. Первого рабочего адреса для скаляра u16 пока нет. При его добавлении задать диапазон, размер и обработчик на обоих концах. Один u16 идёт одним кадром LE, `0x1234 → 34 12`.
- Очередь TSharcTask хранит копии команд. Результат Queued означает приём в очередь. Проверять NotReady, QueueFull, Unsupported, WrongType и OutOfRange. [MASTER](../src/application/accessors/master_setters.cc) при отказе восстанавливает значение после предварительной правки меню и публикует его без записи EEPROM. Последние принятые значения на стороне задачи сохраняются при перезапуске DSP. При установленной связи обрабатывать команды в порядке FIFO по одной за проход. При восстановлении DSP применять последнее запрошенное состояние Master.
- [session.cc](../src/application/dsp_control/session.cc) управляет READY, INFO, записью пары, кодеком и повторным подключением. Начальное значение 127/127, без чтения MASTER и загрузки пресетов. Восстановление обходит setter, EEPROM и уведомления. [telemetry.cc](../src/application/dsp_control/telemetry.cc) опрашивает SYS и разбирает именованные поля. Между последовательными изменениями громкости даётся проход телеметрии. Реальные измерения доступны для IN/OUT.
- [frame.cc](../src/application/dsp_control/frame.cc) проверяет длину по адресу, передаёт заголовок и тело, закрывает кадр через [bus.cc](../src/application/dsp_control/bus.cc). Неполные чтения отбрасываются. На SHARC запись публикуется только после снятия CS и проверки всего кадра. Подробности в [SPI v1](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/blob/dev/docs/spi-control-v1.md).

### Граница миграции

Старые адреса dsp_module_address_t и позиции применяются для STEREO. В парной сборке TSharcTask::setParameter переводит только явно подключённые старые адреса (Gate); остальные возвращают Unsupported даже при численном совпадении, например PRESET_VOLUME=1. В старых setters пока остаются особенности разбиения байтов и отдельные команды enable. Значения этих эффектов доступны модели и Console, обработку на новом SHARC предстоит подключать по модулям. Отдельно проверить служебные действия Tap Tempo, предпросмотр IR и смену пресета.

### Приёмка

1. Запустить `sh tests/dsp/run.sh` и `sh tests/codec/run.sh`. Хост проверяет TTranslator на входных строках, регистрацию обработчиков, дескриптор, очередь, SPI и SHARC. Модели заменяют RTOS, доставку в UI, вывод Console и физическую периферию. Для STEREO отдельно проверяется синтаксис задачи и setters с заглушками SDK. Сравнить wire.h в обоих репозиториях.
2. На стенде открыть MASTER, изменить значение энкодером и командой CDC. Сверить экран, уведомление, сохранение, кадр и действующий уровень. Повторить для GateThresh через панель, MIDI и USB, проверяя модель и Console.
3. Проверить четыре кнопки при длительном нажатии и доступе к DataFlash, направление и клик энкодера, семь кнопок и три FS серийных плат. Повторить при непрерывном MIDI, измерить задержку и пропуски событий. Проверить холодный старт и загрузку DXE без перезапуска STM32.

## Меню A2-Full

MONO/DEV_BOARD: MainMenu → Down → A2FullModulesMenu, верхний ряд GT, FX1, NAM, IR, FX2, RV; Down открывает существующие GuiModules::createGateMenu/createChorusMenu, NamBrowserMenu/CabBrowserMenu, GuiModules::createFlangerMenu/createReverbMenu соответственно, Up возвращает на уровень выше, энкодер выбирает и переключает модуль. Если файла ещё нет, нажатие энкодера открывает его браузер. LegacyModulesMenu сохраняет старую навигацию и сохранение пресетов для STEREO. Для A2-Full сохранение пресета пока не подключено.

TIM4_IRQHandler → UITask->task() → UI_TASK → currentMenu->task() → refresh(). Для CPU используется сохранённый результат SYS.LOAD, average/budget, округление целого процента; это загрузка Audio ISR, не всего ядра. При отсутствии валидного окна или связи отображается --%. CPU центрируется горизонтально на второй строке (page 2) по длине текста; при сокращении текста очищается только прежняя область. Повторная отрисовка не чаще 800 мс и только при изменении числа, иконки используют прежний EffectIcon и blinkFlag. Другие асинхронные события продолжают использовать UI_REFRESH_MENU. Таймеры и интервалы обмена SPI не изменены.

NAM_ENABLE 02:00 u8 0/1 использует существующую очередь параметров и nam_on_setter. Session публикует однословные снимки состояния NAM и CPU; NAM доступен после подтверждённой активации. При разрыве связи подтверждение модели теряется; повторно выбрать файл. Во время загрузки переключение запрещено. Новое имя USB-команды не введено. IR preview/confirm/restore через ту же файловую задачу и BulkLink; не добавлять второй источник PCM или SPI из UI.

## Модуль Gate

GateDesc, gate_on/threshold/attack/decay_setter, Console ng_on/ng_th/ng_at/ng_dc и MIDI GateOnOff/GateThresh остаются прежними. A2FullModulesMenu добавляет GT, открывает GuiModules::createGateMenu без изменений и вызывает gate_on_setter при клике энкодера. В TSharcTask::setParameter(dsp_module_address_t,...) явная трансляция DSP_ADDRESS_MODULES_ENABLE/ENABLE_GATE и DSP_ADDRESS_GATE (threshold/attack/decay) → WIRE_GATE 04. Скалярные u8: enable 0/1, остальные 0..127. Session хранит принятые значения и повторяет их после reconnect (коэффициенты перед enable). Начальная модель OFF, 64/0/8 совпадает с SHARC. Старые UI API не меняются; глобальный гейт STM32 и STEREO не затрагиваются. Как и у прочих старых setters, локальное редактирование не подтверждает доставку при переполненной очереди. Новая проверка на уровне транспорта не меняет историческое поведение default_param_setter для ошибочных внешних значений; допустимый диапазон панели/MIDI/Console — 0..127.

### Скругление иконок

Общая `effect_icon()` рисует прежнюю область 15×11 (две страницы по 8 пикселей) с удалением трёх пикселей в каждом углу. Шрифт 5×7, шаг 18, состояния OFF/ON/blink и API DisplayTask прежние, включая LegacyModulesMenu. Верхние 11 строк каждой области используются, нижние пять очищаются. `effect_icon_std()` 15×11 и `effect_icon_big()` 21×11 используют общий растеризатор с теми же масками скругления. Существующий `effect_icon()` выбирает ширину по третьему символу NUL-terminated имени; очередь и `DisplayTask::EffectIcon()` не изменены. Шаг по фактической ширине + 3. Цепочка GT/FX1/NAM/IR/FX2/RV занимает 123 из 128 пикселей, начальные x=2,20,44,68,86,110. LegacyModulesMenu передаёт прежние двухсимвольные имена и сохраняет раскладку.

FX1 временно связан с Chorus, FX2 — с Flanger, RV — с Reverb. Переиспользованы старые фабрики меню, дескрипторы, setters и enable-поля текущего пресета. DSP этих эффектов ещё не подключён: legacy-команды возвращают Unsupported, поэтому редактирование и иконки отражают только запрошенное локальное состояние, не обработку звука. Протокол и SHARC этой UI-правкой не меняются.

NAM browser supports nested directories via absolute FatFs paths owned by FileSystemTask (no f_chdir); `..` restores the parent selection, Up exits the menu. `refresh()` displays folder, file and operation status only; loading time collection removed. Invalid IR WAV returns an error response without changing DSP gain or uploading PCM.

В ветке feature/usb-audio см. [USB stage 1](usb-audio.md): LegacyModulesMenu снова открывается с экрана пресетов; TinyUSB предоставляет три отдельных профиля: Serial с CDC Notification, USB Audio с Explicit Feedback и MSC (внутренний том DataFlash принадлежит хосту исключительно). В будущем исследовать Adaptive + ASRC по ROADMAP. DSP-протокол и обработчики параметров не изменены.
