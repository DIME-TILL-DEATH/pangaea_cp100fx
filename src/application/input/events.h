#pragma once
#include <stdint.h>

enum TEncStep { ENC_COUNTERCLOCKWISE_STEP = 1, ENC_CLOCKWISE_STEP };
enum TFSWNum { FSW_NONE = -1, FSW_DOWN, FSW_CONFIRM, FSW_UP };

struct TKeysEvents {
    uint8_t keyUp, keyDown;
    uint8_t key1, key2, key3, key4, key5;
};

struct TFswEvents { TFSWNum fsw; };

struct TEncoderEvents {
    uint8_t pressed, updated;
    TEncStep state;
};
