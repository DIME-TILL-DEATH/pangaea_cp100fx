# CP100FX STM32 — Roadmap

## Current baseline

The DEV_BOARD PN_EB_V1A STM32 firmware initializes AK4621 over SPI2 while SHARC is loaded and run independently from CCES. The owner confirmed audible audio at the headphone output with this arrangement.

## Development stages

1. **DEV_BOARD codec/peripheral baseline — complete**
   - DEV_BOARD pin mapping is aligned with PN_EB_V1A schematic.
   - STM32 SPI2 configures AK4621; STM32 I2S3 remains slave.
   - STM32 does not reset, boot, or send runtime commands to standalone SHARC.

   - Resetting STM32 after SHARC startup restored audio. Verify PC15 level-based startup in both orders and after reloading the DSP.

2. **Runtime control integration**
   - [Двунаправленный транспорт](docs/dsp-control.md) реализован за DSP_SPI_CONTROL=1. Хостовые тесты прошли. На стенде проверить READY, CS, первое слово MISO, кодек, повторный запуск и задержку управления под нагрузкой.
   - Вход и выход передаются по SPI. Подключать PREAMP, AMP, CAB1 и CAB2 по мере появления соответствующих модулей. Добавить пакетные параметры с enabled и блочную передачу IR и модели.
   - В поставляемой прошивке STM32 загружает парный образ SHARC. Использовать единый runtime без совместимости с legacy.
   - Preserve current DEV_BOARD standalone behavior unless its role is explicitly changed.
   - Keep READY/handshake, SPI framing and parameter packet definitions synchronized.

3. **Production variants**
   - Verify MONO/STEREO GPIO, codec and SHARC pin mappings against the correct hardware schematics.
   - Verify the paired boot sequence and new runtime on each supported board.

4. **Release readiness**
   - Maintain reproducible build options and programming procedures.
   - Validate the complete device startup and UI/control behavior with the integrated SHARC firmware.

## Отдельные будущие задачи

- Тюнер и USB-аудио. Проверить передачу чистого входа по I²S при сохранении частоты аудиотракта, фильтрацию и децимацию.
- Delay и Tap Tempo. Перейти от счётчика кадров I²S к монотонному таймеру. Согласовать с SHARC диапазон и передачу времени задержки в миллисекундах.

See the SHARC repository [ROADMAP.md](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/blob/dev/ROADMAP.md) for shared audio/DSP milestones.
