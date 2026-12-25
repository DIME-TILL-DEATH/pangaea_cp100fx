#pragma once
using SemaphoreHandle_t = bool*;
inline SemaphoreHandle_t xSemaphoreCreateBinary() { static bool signalled; return &signalled; }
inline void xSemaphoreGiveFromISR(SemaphoreHandle_t sem, int*) { *sem = true; }
inline void xSemaphoreTake(SemaphoreHandle_t sem, TickType_t wait)
{
    if (!*sem) tick += wait;
    *sem = false;
}
