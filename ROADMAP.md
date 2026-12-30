# CP100FX STM32 — Roadmap

## Реализовано

- DEV_BOARD/MONO: выбор соответствующего LDR, однократная загрузка, READY/INFO/MASTER, защита кодека, диагностика холодного старта и reconnect через существующий TSharcTask. DEV_BOARD bring-up подтверждён владельцем 28.12.2026. [Запуск и SPI](docs/dsp-control.md).
- [DSP3](docs/spi-control.md): единый wire.h с SHARC, 16 слотов, TYPE/ENABLE/local U16, SLOT_STATUS, общий bulk для NAM/IR, подтверждение назначения, восстановление скаляров. Владельцем подтверждена работа парной схемы на приборе; полноценная квалификация всех комбинаций отдельно.
- [Runtime и accessors](docs/control-architecture.md): экземпляры и значения в SlotParameters; схемы модулей в собственных *_parameters.h, общий каталог, тип/конфигурация пресета и FX-группы с необязательным EQ. Существующие UI/Console/MIDI пути переиспользуются; STEREO backend пока legacy. DIME-format.xml — источник правил оформления.
- A2-Full UI: прежние 6 иконок, A2FullFxMenu с CPU, два независимых EQ/FX редактора; Resonance Filter только FX1, RV резерв. Pre/Post только CLASSIC. Никаких новых задач.
- [NAM](docs/nam-browser.md): SD, оригинальный JSON WaveNet/SlimmableContainer, N2P1 pack/upload, enable/warmup, абсолютные пути. [IR](docs/ir-browser.md): WAV 48k/24 mono, preview/confirm/restore по CRC, enable/volume/pan, асинхронный ответ и DSP error. Общий фильтр/сортированный курсор без ограничения навигации 64 файлами, счётчик и UNSUPPORTED на 4 периода мигания.
- [USB stage 1](docs/usb-audio.md): TinyUSB, раздельные CDC Notification, DataFlash MSC и UAC2 async explicit feedback. USB Audio пока синтетический capture и playback sink, не реальный аудиотракт.
- [Парный CI](https://github.com/DIME-TILL-DEATH/pangaea_cp100fx/actions/runs/52729352068) до squash PASS, в том числе DEV_BOARD/MONO host, STEREO syntax, двухэкземплярные FX, смена типа, bulk, каталог >64, браузеры и replay. Полная целевая сборка и стенд не заменяются хостовыми тестами.

- SYS.MEMORY: чтение стартового отчёта SDRAM один раз на подключение DSP3, `sdramStatus()`, DEV_BOARD timeout 15 с. Полный тест и инициализация пула на SHARC подтверждены через CCES; отдельный холодный SPI boot и чтение нового отчёта отложены владельцем до комплексной приёмки. [Диагностика](docs/spi-control.md).

## Приёмка текущего A2-Full

1. Собрать DEV_BOARD и MONO с актуальными LDR SHARC dev. Проверить границы LDR, Flash/RAM, MAP, стеки FileSystemTask/UITask и свободный heap. Холодный старт без CCES, SPI Master Boot, INFO DSP3, 127/127, mute; DXE reload без сброса MCU. Проверить SYS.MEMORY и длительность полного DEV_BOARD теста; 15 с — запас, не измерение. Отдельно STEREO legacy build и поведение.
2. Проверить панель: SB5 до/после поворота энкодера; выяснить отсутствие изменений PA0/PA1 при SB2/SB3 на прежнем стенде. PA0…PA3/PC6/PA4 при DataFlash, маркировка и геометрия AT45DB641; MONO EXTI9/SD/74HC165. Не форматировать неизвестный носитель.
3. Проверить MASTER, Gate, IR, FX1/FX2 и EQ1/EQ2 на панели, MIDI и доступных Console-командах, независимость экземпляров, отказ назначения и очередь при нагрузке; индикация ошибок TYPE в UI. Сверить допустимость комбинаций с измеренным CPU/SRAM на SHARC.
4. NAM: время до ACTIVE, Prep/Send/DSP/All для JSON и N2P1, дополнительная инспекция JSON при прокрутке, обрыв чтения, извлечение SD, профиль без IMPULSE, Master во время загрузки. Уточнить распознавание несовместимых архитектур (A1 и другие). IR: нормализация, hot swap, cancel/confirm, ошибка формата, возврат после 4 blink periods, прежний DSP/FIRA fault при повторном входе в браузер; причина пока не подтверждена.
5. Проверить reconnect и повторную загрузку контейнеров, реализовать надёжное автоматическое восстановление NAM/IR только в согласованной модели ресурсов. После DSP reset скаляры не восстанавливают сами объекты.
6. USB: квалифицировать три раздельных профиля на Linux/macOS/Windows, CDC и PangaeaApps, MSC exclusive ownership, UAC2 поток/feedback, underrun/overrun. Не подключать физическое I2S без согласования.

## Следующие этапы

- Реализовать [проект постоянного хранения пресетов](docs/preset-persistent-storage-design.md): единый банк 99 позиций Legacy/V1, контейнер с переменными секциями, DataFlash → SD с подтверждением при нехватке места, безопасная замена и восстановление после сбоя питания. Согласовать с SHARC подготовленный SDRAM-банк, протокол и квалификацию быстрого переключения; проверить миграцию и совместимость приложений. JSON не разбирать на критическом пути переключения.
- Реализовать CLASSIC и A2LIGHT совместно с SHARC, активный тип из runtime пресета вместо boot backend, конфигурации меню и DSP slots, переключение аудиопрофиля с подтверждением. Перевести STEREO на общий DSP3 после соответствующего LDR и квалификации. Не менять упакованный Legacy формат случайными правками.
- Универсальный Console/remote API и MIDI targets: slot/expectedType/parameter, снимки, статус и уведомления, каталог/версия схемы по необходимости. Переиспользовать общую модель; согласовать интерфейс с PangaeaApps, не привязывать к двоичному формату пресета.
- Подключение Reverb/Delay и остальных согласованных модулей после DSP-измерений. Delay/Tap Tempo: общий TIME_MS U16, монотонный таймер вместо счётчика I2S, переходы и хвосты по парному контракту.
- Тюнер и USB-аудио: поток чистого входа, фильтрация/децимация при сохранении частоты аудиотракта.

## USB Audio — отдельное исследование

- Прежний composite без CDC Notification перечислялся на macOS/Ubuntu, но Linux cdc_acm отказался (probe -22). Согласованный текущий режим — отдельные CDC, MSC и async UAC2.
- Исследовать CDC + UAC2 Adaptive Playback для освобождения IN endpoint под Notification при ограничениях STM32F405. SHARC остаётся clock master. Оценить ASRC playback/capture, дрейф независимых часов и DEV_BOARD 48828,125 ↔ USB 48000 Гц.
- Сравнить explicit feedback и adaptive + ASRC по aliasing/THD+N, задержке, CPU/RAM, FIFO, underrun/overrun и совместимости драйверов macOS/Linux/Windows. Проверить редактор/CDC при duplex. Реализация только после согласования; MSC отдельно.

[SHARC ROADMAP](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/blob/dev/ROADMAP.md) · [Документация](docs/README.md).
