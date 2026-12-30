# Handoff — feature/full-sdram

Парная SHARC feature/full-sdram: полный тест 32 МиБ через CCES на DEV_BOARD подтверждён владельцем; Debug/Release штатно включают тест и внешний пул. STM32 запрашивает SYS.MEMORY один раз на подключение, sdramStatus() возвращает -1 при отсутствии отчёта. DEV_BOARD startup timeout 15 с; STEREO legacy. Протокол не менялся в этапе менеджера памяти. [SPI](docs/spi-control.md), [память SHARC](https://github.com/DIME-TILL-DEATH/cp100fx-SHARC/blob/feature/full-sdram/docs/nam/production-memory.md).

Владелец отложил отдельную проверку холодного SPI boot до комплексного теста. Следующий шаг: paired host regression, сборка STM32 и установка нового DEV_BOARD Release LDR после CCES build; проверить отчёт, длительность и NAM/audio в ходе комплексного теста. MONO отдельно.
