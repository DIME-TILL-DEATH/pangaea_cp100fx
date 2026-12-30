#include "usb_task.h"
#include "../usb/device.h"
#include "codec.h"
#include "sharc_task.h"

TUsbTask* UsbTask = nullptr;

bool TUsbTask::start(TMode value)
{
    if (active_ || !Usb::cablePresent()) return false;
    if (value != mCDC && value != mMSC && value != mAudio) return false;

    m_mode = value;
    stopRequested = false;
    active_ = true; // publish the mode and request last
    return true;
}

void TUsbTask::SendDataCDC(uint8_t* data, size_t len)
{
    Usb::serialWrite(data, len);
}

void TUsbTask::Code()
{
    for (;;) {
        if (!active_) {
            Delay(5);
            continue;
        }

        const TMode requested = m_mode;
        if (!Usb::cablePresent() || stopRequested ||
            !Usb::start(static_cast<Usb::Mode>(requested))) {
            active_ = false;
            continue;
        }

        if (requested == mMSC) {
            CODEC_Mute();
            SharcTask->setParameter(DSP_ADDRESS_TUNER_PROCESS, 0, 0);
        }

        // USB suspend or bus reset is not cable removal. PA9 remains
        // input and is debounced independently of enumeration state.
        TickType_t missingSince = 0;
        bool missing = false;
        while (!stopRequested) {
            Usb::service();

            if (Usb::cablePresent()) {
                missing = false;
            } else if (!missing) {
                missingSince = xTaskGetTickCount();
                missing = true;
            } else if (xTaskGetTickCount() - missingSince >= pdMS_TO_TICKS(20)) {
                break;
            }
        }

        Usb::stop();
        if (requested == mMSC) {
            // Keep exclusive DataFlash ownership until the original
            // reset/remount sequence; host may have edited preset files.
            NVIC_SystemReset();
        }
        active_ = false;
    }
}
