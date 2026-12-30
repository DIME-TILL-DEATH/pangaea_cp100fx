# Handoff — feature/full-sdram

Парная ветка SHARC feature/full-sdram: стартовый тест 32 МиБ и SYS.MEMORY. STM32 запрашивает отчёт один раз на подключение, sdramStatus() возвращает -1 при отсутствии отчёта. DEV_BOARD startup timeout 15 с; STEREO legacy. [SPI](docs/spi-control.md).

Следующий шаг: paired host regression, сборка STM32 и установка нового DEV_BOARD SDRAM LDR после CCES build; холодный запуск, отчёт и длительность теста. MONO отдельно после квалификации платы.
