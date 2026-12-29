#include "device.h"
#include "tinyusb_sdk.h"
#include "semphr.h"
#include "../periphery/usb_hw.h"
#include "storage.h"
#include "ff.h"

namespace {
Usb::Mode selected = Usb::Mode::Serial;
SemaphoreHandle_t wake;
bool initialized;
}

namespace Usb {
bool serialInit();
void installConsole();

Mode mode() { return selected; }
bool cablePresent() { return UsbHardware::vbus(); }

bool start(Mode value)
{
    selected = value;
    if (!wake) wake = xSemaphoreCreateBinary();
    if (!wake) return false;

    if (value == Mode::Storage) {
        // Acquire the legacy DataFlash (drive 1), not the NAM/IR microSD.
        if (!storage_begin_export()) return false;
        f_mount(nullptr, "1:", 0);
    } else if (value == Mode::Serial && !serialInit()) {
        return false;
    }

    storageReset();
    audioReset();
    serialReset(value == Mode::Serial);
    UsbHardware::init();

    const tusb_rhport_init_t init = {TUSB_ROLE_DEVICE, TUSB_SPEED_FULL};
    if (!tusb_init(0, &init)) {
        if (tud_inited()) tud_deinit(0);
        UsbHardware::deinit();
        serialReset(false);
        if (value == Mode::Storage) storage_end_export();
        return false;
    }

    initialized = true;
    if (value == Mode::Serial) installConsole();
    return true;
}

void service()
{
    if (!initialized) return;

    // Drain queued IRQ events without waiting inside TinyUSB. The event
    // semaphore wakes us promptly for ISO transfers even between RTOS ticks.
    tud_task_ext(0, false);
    if (selected == Mode::Serial) serialService();
    else if (selected == Mode::Audio) audioService();

    xSemaphoreTake(wake, 1);
}

void stop()
{
    serialReset(false);
    audioReset();
    if (!initialized) return;

    tud_deinit(0);
    UsbHardware::deinit();
    initialized = false;
    // MSC retains ownership until the legacy system-reset-on-unplug.
}

}

extern "C" uint8_t usb_profile()
{
    return static_cast<uint8_t>(Usb::mode());
}

extern "C" bool usb_storage_mode()
{
    return Usb::mode() == Usb::Mode::Storage;
}

extern "C" void tud_event_hook_cb(uint8_t, uint32_t, bool inIsr)
{
    if (!wake) return;
    if (inIsr) {
        BaseType_t woken = pdFALSE;
        xSemaphoreGiveFromISR(wake, &woken);
        if (woken) TScheduler::Yeld();
    } else {
        xSemaphoreGive(wake);
    }
}

extern "C" void tud_mount_cb()
{
    Usb::audioReset();
}

extern "C" void tud_umount_cb()
{
    Usb::audioReset();
}
