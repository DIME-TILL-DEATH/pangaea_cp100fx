# Handoff — feature/ir-control

- Парная ветка SHARC: feature/ir-fira. Один моно IR 4096, вход L, стереовыход volume/pan.
- A2FullModulesMenu (GT/NM/IR + CPU) для MONO/DEV_BOARD, LegacyModulesMenu для STEREO. SB4=Down, SB5=Up; refresh() из штатного UI_TASK, CPU ~800 мс. NAM_ENABLE согласован с SHARC. CabBrowserMenu снова поддерживает предварительное прослушивание и отмену через новый общий пакетный транспорт.
- Gate использует прежние GateDesc, setters и меню; в TSharcTask перевод legacy адресов в WIRE_GATE. SHARC sidechain считывает ADC, gain после NAM перед IR.
- Следующий шаг: собрать обе прошивки, проверить host suite и работу на DEV_BOARD/MONO, MAP и NAM+IR, навигацию, enable и восстановление IR. См. [IR](docs/ir-browser.md), [NAM](docs/nam-browser.md), [архитектура](docs/control-architecture.md). Аппаратные тесты ещё не выполнены.
