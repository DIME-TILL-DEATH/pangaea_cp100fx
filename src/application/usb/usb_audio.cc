#include "device.h"
#include "tinyusb_sdk.h"
#include "usb_layout.h"

namespace {
// Enumeration/stream test only. The source and sink run in USB task
// context and have no connection to I2S, codec, SHARC or DSP framework.
bool feedbackPending;
bool playbackOpen;
unsigned phaseL, phaseR;
volatile uint32_t capturedFrames, receivedFrames, badPackets;

int16_t triangle(unsigned phase, unsigned period)
{
    // Small deterministic test tone; no floating point or table needed.
    const unsigned half = period / 2;
    const unsigned ramp = phase < half ? phase : period - phase;
    return int16_t(int(ramp * 8192u / half) - 4096);
}
}

namespace Usb {
void audioReset()
{
    playbackOpen = feedbackPending = false;
    phaseL = phaseR = 0;
    capturedFrames = receivedFrames = badPackets = 0;
}

void audioService()
{
    if (!tud_ready() || !playbackOpen || !feedbackPending) return;

    // 48 frames per USB millisecond, 16.16. Replace with measured clock
    // feedback only when the physical audio transport is implemented.
    if (tud_audio_fb_set(CP_USB_FRAMES_PER_MS << 16))
        feedbackPending = false;
}
}

extern "C" bool tud_audio_get_req_entity_cb(uint8_t rhport, tusb_control_request_t const* req)
{
    const unsigned entity = req->wIndex >> 8;
    const unsigned itf = req->wIndex & 255;
    const unsigned control = req->wValue >> 8;
    if (entity != CP_USB_CLOCK_ID || itf != CP_USB_AUDIO_CONTROL || (req->wValue & 255))
        return false;

    if (control == AUDIO_CS_CTRL_SAM_FREQ) {
        if (req->bRequest == AUDIO_CS_REQ_CUR) {
            uint32_t rate = CP_USB_RATE;
            return tud_audio_buffer_and_schedule_control_xfer(rhport, req, &rate, sizeof rate);
        }
        if (req->bRequest == AUDIO_CS_REQ_RANGE) {
            // UAC2 RANGE: one little-endian subrange, MIN=MAX, RES=0.
            uint8_t range[] = {1, 0, 0x80, 0xbb, 0, 0, 0x80, 0xbb, 0, 0, 0, 0, 0, 0};
            return tud_audio_buffer_and_schedule_control_xfer(rhport, req, range, sizeof range);
        }
    }

    if (control == AUDIO_CS_CTRL_CLK_VALID && req->bRequest == AUDIO_CS_REQ_CUR) {
        uint8_t valid = 1;
        return tud_audio_buffer_and_schedule_control_xfer(rhport, req, &valid, sizeof valid);
    }

    return false;
}

extern "C" bool tud_audio_set_itf_cb(uint8_t, tusb_control_request_t const* req)
{
    if ((req->wIndex & 255) == CP_USB_AUDIO_PLAYBACK) {
        playbackOpen = (req->wValue & 255) != 0;
        feedbackPending = playbackOpen;
    }
    return true;
}

extern "C" bool tud_audio_set_itf_close_EP_cb(uint8_t, tusb_control_request_t const* req)
{
    if ((req->wIndex & 255) == CP_USB_AUDIO_PLAYBACK)
        playbackOpen = feedbackPending = false;
    return true;
}

extern "C" void tud_audio_feedback_params_cb(uint8_t, uint8_t, audio_feedback_params_t* p)
{
    p->method = AUDIO_FEEDBACK_METHOD_DISABLED;
    p->sample_freq = CP_USB_RATE;
}

extern "C" bool tud_audio_tx_done_pre_load_cb(uint8_t, uint8_t, uint8_t, uint8_t alt)
{
    if (!alt) return true;
    int16_t samples[CP_USB_FRAMES_PER_MS * CP_USB_CHANNELS];
    for (unsigned i = 0; i < CP_USB_FRAMES_PER_MS; ++i) {
        samples[2 * i] = triangle(phaseL, 48);      // 1 kHz left
        samples[2 * i + 1] = triangle(phaseR, 96);  // 500 Hz right
        phaseL = (phaseL + 1) % 48;
        phaseR = (phaseR + 1) % 96;
    }
    const unsigned n = tud_audio_write(samples, sizeof samples);
    capturedFrames += n / (CP_USB_CHANNELS * CP_USB_SAMPLE_BYTES);
    if (n != sizeof samples) ++badPackets;
    return true;
}

extern "C" bool tud_audio_rx_done_post_read_cb(uint8_t, uint16_t, uint8_t, uint8_t, uint8_t)
{
    uint8_t packet[CP_USB_AUDIO_PACKET];
    while (tud_audio_available()) {
        const unsigned n = tud_audio_read(packet, sizeof packet);
        if (!n) break;
        if (n % (CP_USB_CHANNELS * CP_USB_SAMPLE_BYTES)) ++badPackets;
        receivedFrames += n / (CP_USB_CHANNELS * CP_USB_SAMPLE_BYTES);
    }
    return true;
}
