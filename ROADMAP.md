# CP100FX STM32 — Roadmap

## Текущий этап

1. Владелец подтвердил звук на выходе наушников ранней отдельной сборки DEV_BOARD. Для новой пары подтверждены только хостовые тесты.
2. [Холодный старт и повторное подключение](docs/dsp-control.md) реализованы для DEV_BOARD и MONO. Раздельный выбор образов DEV и MONO проверен по символам объектных файлов. Добавить реальные образы, проверить границы образа в MAP, SPI Master Boot, смену направления шины, READY, INFO, запись 127/127 и запуск AK4621 без пресетов. Загрузить второй DXE при работающей STM32. Проверить восстановление последних уровней и mute.
3. На PN_EB_V1A проверить PA0…PA3, кнопку энкодера и PA4 при работе с DataFlash. Проверить маркировку, размер страницы и адресацию AT45DB641 до квалификации записи. На MONO проверить совместную работу EXTI9 и SD, опрос 74HC165. STEREO оставить на прежнем LDR. Затем подключать параметры с enabled, точки PREAMP, AMP, CAB1 и CAB2, блочную передачу IR и модели.

4. **Release readiness**
   - Maintain reproducible build options and programming procedures.
   - Validate the complete device startup and UI/control behavior with the integrated SHARC firmware.

## Архитектура управления на обсуждении

[Предложение](docs/control-architecture.md) включает общий ввод панели для трёх вариантов, единый путь записи из accessors через типизированный setParameter и разделение кадров, состояния сеанса и телеметрии. Первые проверки охватывают существующие MASTER и EXPRESSION. Новые адреса модулей согласовать с SHARC отдельно.

## Отдельные будущие задачи

- Тюнер и USB-аудио. Проверить передачу чистого входа по I²S при сохранении частоты аудиотракта, фильтрацию и децимацию.
- Delay и Tap Tempo. Перейти от счётчика кадров I²S к монотонному таймеру. Согласовать с SHARC диапазон и передачу времени задержки в миллисекундах.

See the SHARC repository [ROADMAP.md](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/blob/dev/ROADMAP.md) for shared audio/DSP milestones.
