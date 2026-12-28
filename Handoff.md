# Handoff — feature/ir-control

- Парная ветка SHARC: feature/ir-fira. Один моно IR 4096, вход L, стереовыход volume/pan.
- Реализован общий пакетный транспорт NAM/IR, WAV parser, выбор через прежний IR Browser и typed setters. Подробности: [IR](docs/ir-browser.md).
- Следующий шаг: собрать обе прошивки, проверить host suite и работу на DEV_BOARD/MONO, в том числе совместный NAM+IR. Режим STEREO остаётся на legacy DSP. Аппаратные тесты ещё не выполнены.
