# CP100FX — парный SPI-протокол DSP3

Актуальный контракт парных веток `dev` SHARC и STM32, DEV_BOARD/MONO. Единственный источник числовых значений — одинаковые [wire.h](../src/application/dsp_control/wire.h) в обоих репозиториях. `tests/dsp/run.sh` проверяет побайтовое совпадение. Legacy STEREO не использует этот ABI.

## Кадр и режим

SPI mode 3, 8 бит MSB first, многобайтные числа LE. SCK = APB1/2 (21 МГц при APB1=42 МГц, фактическое значение требует измерения). CS активен низким. H0 = адрес, бит 7 — чтение; H1 = параметр. После заголовка ожидание READY HIGH, затем ровно wire_length(H0,H1) октетов. CS↑ завершает кадр, READY LOW разрешает следующий. Длина не зависит от назначенного типа. DMA, CRC bulk и тайм-ауты не изменены. READY — транспортная готовность, не подтверждение применения.

| H0 H1 (hex) | Направление | Тело, октеты | Назначение |
|---|---|---:|---|
| 80 00 | R | 4 | INFO = 44 53 50 33 (DSP3) |
| 00 01 | W | 2 | PRESET_MODE, U16 |
| 80 01 | R | 6 | active, requested, result (3×U16) |
| 80 10 | R | 4 | budget cycles |
| 80 11 / 12 | R | 32 | LOAD / FAULTS |
| 80 20…25 | R | 8 | meter |
| 01/81 00 / 01 | W/R | 1 | MASTER LEVEL / EXPRESSION |
| 01/81 7F | W/R | 2 | MASTER pair, 2×U8, не U16 |
| 10…1F 00…23 | W | 2 | слот и скалярный параметр U16 |
| 90…9F E0 | R | 8 | SLOT_STATUS |
| 10…1F F0/F1/F2/F3/F5 | W | 9/1542/4/4/4 | container |
| 90…9F F4 | R | 12 | CONTAINER_STATUS |

Режимы: CLASSIC=0, A2LIGHT=1, A2FULL=2. Реализован A2FULL, остальные получают UNSUPPORTED, активный профиль сохраняется. Смена реального аудиопрофиля в будущем потребует fade/quiescence/rebind вне ISR; фиктивных обработчиков нет.

## Слоты A2-Full

| Slot | Адрес | Роль | Разрешённые TYPE |
|---:|---:|---|---|
| 0 | 10 | EQ1 mono | NONE, EQ |
| 1 | 11 | FX1 mono | NONE, Chorus, Flanger, Phaser, Tremolo, Resonance Filter |
| 2 | 12 | NAM mono | NAM_A2FULL |
| 3 | 13 | Gate mono gain | GATE |
| 4 | 14 | IR mono→stereo | IR |
| 5 | 15 | EQ2 stereo | NONE, EQ |
| 6 | 16 | FX2 stereo | NONE, Chorus, Flanger, Phaser, Tremolo |
| 7 | 17 | RV | NONE (заглушка) |
| 8…15 | 18…1F | резерв | UNSUPPORTED |

Слоты следуют аудиопорядку. Sidechain — только исходные ADC samples; в A2-Full Gate читает L до EQ1 и применяет gain после NAM. Внутренние ненулевые ID остаются ключами менеджера SRAM; они не являются wire ID.

TYPE: NONE=0, EQ=1, MASTER_EQ=2 (резерв), CHORUS=3, FLANGER=4, PHASER=5, TREMOLO=6, RESONANCE_FILTER=7, NAM_A2FULL=8, IR=9, GATE=10, REVERB=11 (резерв), NAM_A2LIGHT=12 (резерв).

TYPE=0, ENABLE=1, local position n → parameter 2+n (n=0…31), TIME_MS=34, FREQUENCY_HZ=35. Для фиксированных NAM/IR/Gate ENABLE общий, IR volume=2/pan=3, Gate threshold=2/attack=3/decay=4. Значения соответствуют алгоритму, signed legacy offsets передаются кодом младшего октета в U16; не делить время на две команды. Для пустого слота разрешено ENABLE=0, остальные операции отклоняются. TYPE не включает эффект. Сначала TYPE, дождаться OK, затем параметры, ENABLE последним. Смена типа освобождает старый контекст только после ISR-ack. Никаких аллокаций в ISR.

## SLOT_STATUS

Тело 8 октетов: sequence U16 (инкремент на каждом полном скалярном кадре, wrap), parameter U8, result U8, value U16, boundType U16. Статус относится к последнему скалярному кадру данного слота; bulk имеет отдельный STATUS. Result: OK=0, PENDING=1, BUSY=2, INVALID_TYPE=3, INVALID_PARAMETER=4, NO_MEMORY=5, INIT_FAILED=6, DISABLE_FAILED=7, UNSUPPORTED=8. При PENDING опрашивать тот же статус до результата, не посылать другие операции этого слота. Последовательность, параметр и значение позволяют отбрасывать устаревшие ответы. При NO_MEMORY preflight старый контекст остаётся; после неудачной init возможен NONE. OK означает принятие запроса/готовность экземпляра, не обязательно завершение аудио fade. Пример Chorus в FX1: `11 00 03 00`, `91 E0` → pending/ok, затем `11 03 40 00` (Rate=64), `11 01 01 00` (enable).

## Container (логическое хранилище) и bulk transfer (транспорт)

У NAM и IR один неявный container 0. Адрес — слот, команда — parameter. Общая геометрия тела:
- F0 BEGIN: id U16, format U8, object CRC32 U32, frame CRC16 U16 (9).
- F1 DATA: id U16, index U16, payload 1536, CRC16 (1542).
- F2 COMMIT / F3 ABORT / F5 ACTIVATE: id U16, CRC16 (4).
- F4 STATUS (read): id U16, state U8, error U8, next U16, object CRC32 U32, CRC16 (12).
CRC16/IBM-3740 включает H0,H1 и тело до CRC; CRC32 покрывает весь образ (50556 октетов NAM или 12288 октетов IR); транспортное дополнение последнего NAM DATA до 1536 октетов входит только в CRC16. Нулевое дополнение IR до 4096 отсчётов является частью образа. ID ненулевой идентификатор операции, не ID контейнера. DATA принимается по порядку, STATUS подтверждает next. COMMIT валидирует объект, ACTIVATE публикует только проверенный. NAM 50556 octets/33 chunks, IR 12288/8; последняя передача фиксированной длины. NAM uses N2P1, IR uses PCM24. Обработчики сохраняют разные состояния и правила аппаратной активации. Пустой/неподдерживаемый слот отклоняет запись bulk и возвращает STATUS с id=0. После reset нужны повторная загрузка контейнеров и восстановление параметров, скаляры не заменяют коэффициенты. STM32 сериализует bulk через существующую очередь SharcTask; никакого нового транспорта.


См. [запуск и транспорт STM32](dsp-control.md), [модель управления](control-architecture.md) и [реализацию SHARC](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/blob/dev/docs/spi-control.md).

### SYS.MEMORY — startup SDRAM report

Read 80 13, 32 octets, eight U32 LE: status, tested words, available cold words (excludes NAM reservation), SDCLK Hz, failing word offset from MS0, expected, observed, SDSTAT. Status 0 OFF, 1 CHECKING, 2 READY, 3 LAYOUT_ERROR, 4 CLOCK_ERROR, 5 BUSY, 6 CONFIG_ERROR, 7 TIMEOUT, 8 DATA_ERROR. READY can represent a partial test; full pass requires tested=8388608 and available=8375808. Failure fields meaningful for DATA_ERROR; OFF returns all zeros. No write/retest. Paired STM32 queries once per connection via telemetry; older DSP3 without this extension cannot supply the report.

DspControl::readMemory is a foreground SPI operation owned by TSharcTask. The session caches the complete report in telemetry.memory and exposes sdramStatus() (-1 unavailable) as a single-word snapshot. Reconnect invalidates the previous result. A missing diagnostic is not an audio fault. DEV_BOARD startup timeout is 15 s to accommodate the full SDRAM test; elapsed time still needs measurement. STEREO stays legacy.
