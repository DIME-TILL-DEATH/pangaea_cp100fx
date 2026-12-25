# CP100FX STM32 — Roadmap

## Current baseline

The DEV_BOARD PN_EB_V1A STM32 firmware initializes AK4621 over SPI2 while SHARC is loaded and run independently from CCES. The owner confirmed audible audio at the headphone output with this arrangement.

## Development stages

1. **DEV_BOARD codec/peripheral baseline — complete**
   - DEV_BOARD pin mapping is aligned with PN_EB_V1A schematic.
   - STM32 SPI2 configures AK4621; STM32 I2S3 remains slave.
   - DEV_BOARD keeps reset and image loading under CCES control. Runtime SPI is enabled by default.

   - Resetting STM32 after SHARC startup restored audio. Verify PC15 level-based startup in both orders and after reloading the DSP.

2. **Runtime control integration**
   - [Единый запуск](docs/dsp-control.md) реализован. Парные тесты прошли для обоих порядков запуска и повторного старта DSP. Проверить на стенде PC15, первое слово MISO, PB8, восстановление громкости и отсутствие ложных CS. При старте пресеты пропускаются.
   - Вход и выход передаются по SPI. Подключать PREAMP, AMP, CAB1 и CAB2 по мере появления соответствующих модулей. Добавить пакетные параметры с enabled и блочную передачу IR и модели.
   - В поставляемой прошивке STM32 загружает парный образ SHARC. Использовать единый runtime без совместимости с legacy.
   - Проверить BOOT_CFG DEV_BOARD, подготовить новый парный LDR, смену владельца SPI2 и холодный старт без CCES.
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
