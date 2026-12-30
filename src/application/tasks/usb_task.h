#ifndef __USB_TASK_H__
#define __USB_TASK_H__

#include "appdefs.h"
#include "usb_layout.h"

class TUsbTask : public TTask
{
public:
    enum TMode { mCDC = CP_USB_MODE_SERIAL, mMSC = CP_USB_MODE_STORAGE,
                 mAudio = CP_USB_MODE_AUDIO };

    bool start(TMode value);
    void requestStop() { stopRequested = true; }
    bool active() const { return active_; }
    bool storageActive() const { return active_ && m_mode == mMSC; }
    void SendDataCDC(uint8_t* data, size_t len);

private:
    void Code() override;
    volatile TMode m_mode = mCDC;
    volatile bool active_ = false;
    volatile bool stopRequested = false;
};

extern TUsbTask* UsbTask;
#endif
