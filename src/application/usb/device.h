#pragma once
#include <stdint.h>
#include <stddef.h>
#include "usb_layout.h"

namespace Usb {
enum class Mode : uint8_t { Serial = CP_USB_MODE_SERIAL, Storage = CP_USB_MODE_STORAGE,
                            Audio = CP_USB_MODE_AUDIO };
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
extern "C" uint8_t usb_profile(void);
extern "C" bool usb_storage_mode(void);
