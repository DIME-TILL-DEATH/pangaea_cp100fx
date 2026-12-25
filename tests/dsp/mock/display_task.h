#pragma once
struct FakeDisplay { void LedWrite() {} };
static FakeDisplay display;
static FakeDisplay *DisplayTask = &display;
