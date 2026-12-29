# Handoff — feature/ir-control

- Парная ветка SHARC: feature/ir-fira. Один моно IR 4096, вход L, стереовыход volume/pan.
- A2FullModulesMenu (GT/FX1/NAM/IR/FX2/RV + центрированный CPU) для MONO/DEV_BOARD, LegacyModulesMenu для STEREO. SB4=Down, SB5=Up; refresh() из штатного UI_TASK, CPU ~800 мс. NAM_ENABLE согласован с SHARC. CabBrowserMenu снова поддерживает предварительное прослушивание и отмену через новый общий пакетный транспорт.
- Gate использует прежние GateDesc, setters и меню; в TSharcTask перевод legacy адресов в WIRE_GATE. SHARC sidechain считывает ADC, gain после NAM перед IR.
- FX1/FX2/RV пока только существующие меню и локальные setters Chorus/Flanger/Reverb; DSP не подключён. Скруглённые двух- и трёхсимвольные иконки через прежний DisplayTask API.
- NAM: вложенные папки и `..`, без времени загрузки; IR: ошибка WAV не отправляет DSP volume, закрываются файлы и возвращается ответ. Проверить на стенде 44.1/96 kHz → 48 kHz.
- Следующий шаг: собрать обе прошивки, проверить host suite и работу на DEV_BOARD/MONO, MAP и NAM+IR, навигацию, enable и восстановление IR. См. [IR](docs/ir-browser.md), [NAM](docs/nam-browser.md), [архитектура](docs/control-architecture.md). Аппаратные тесты ещё не выполнены.
