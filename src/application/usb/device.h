#pragma once
#include <stdint.h>
#include <stddef.h>

namespace Usb {
enum class Mode : uint8_t { AudioSerial, Storage };
bool start(Mode mode);
void service();
void stop();
bool cablePresent();
Mode mode();

void serialReset(bool enabled);
void serialService();
size_t serialWrite(const void* data, size_t size);

void audioReset();
void audioService();
void storageReset();
}

/* C descriptor callbacks also need the selected profile. */
extern "C" bool usb_storage_mode(void);
