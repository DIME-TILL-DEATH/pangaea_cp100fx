#include "tusb.h"
#include "usb_layout.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static uint8_t profile;
uint8_t usb_profile(void) { return profile; }
void usb_serial_number(char out[25]) { memcpy(out, "1234567890ABCDEF12345678", 25); }

static unsigned le16(uint8_t const* p) { return p[0] | ((unsigned)p[1] << 8); }

static unsigned check_config(uint8_t selected)
{
    profile = selected;
    const bool serial = profile == CP_USB_MODE_SERIAL;
    const bool msc = profile == CP_USB_MODE_STORAGE;
    const bool audio = profile == CP_USB_MODE_AUDIO;
    uint8_t const* cfg = tud_descriptor_configuration_cb(0);
    assert(cfg && cfg[0] == 9 && cfg[1] == TUSB_DESC_CONFIGURATION);
    assert(tud_descriptor_configuration_cb(1) == NULL);

    unsigned len = le16(cfg + 2);
    assert(len == TUD_CONFIG_DESC_LEN + (msc ? TUD_MSC_DESC_LEN :
                          serial ? TUD_CDC_DESC_LEN : CP_USB_AUDIO_DESC_LEN));
    assert(cfg[4] == (msc ? 1 : serial ? 2 : 3));

    unsigned iface = 255, alt = 0, expected = 0, count = 0;
    unsigned in = 0, out = 0, interfaces = 0, alts = 0, formats = 0, notify = 0;
    for (unsigned i = 9; i < len; i += cfg[i]) {
        uint8_t const* d = cfg + i;
        assert(d[0] >= 2 && i + d[0] <= len);

        if (d[1] == TUSB_DESC_INTERFACE) {
            assert(count == expected);
            iface = d[2]; alt = d[3]; expected = d[4]; count = 0;
            assert(iface < cfg[4] && alt <= 1);
            if (!alt) interfaces |= 1u << iface;
            else alts |= 1u << iface;

            if (serial) {
                assert(!alt);
                assert(d[5] == (iface == CP_USB_CDC_CONTROL ? TUSB_CLASS_CDC : TUSB_CLASS_CDC_DATA));
                assert(expected == (iface == CP_USB_CDC_CONTROL ? 1 : 2));
            } else if (msc) {
                assert(d[5] == TUSB_CLASS_MSC && !alt && expected == 2);
            } else {
                assert(d[5] == TUSB_CLASS_AUDIO);
                if (iface == CP_USB_AUDIO_CONTROL) assert(!alt && !expected);
                else assert(expected == (!alt ? 0 : iface == CP_USB_AUDIO_PLAYBACK ? 2 : 1));
            }
        } else if (d[1] == TUSB_DESC_ENDPOINT) {
            assert(d[0] >= 7 && iface != 255);
            unsigned ep = d[2] & 15, bytes = le16(d + 4);
            unsigned* used = d[2] & 128 ? &in : &out;
            assert(ep >= 1 && ep <= 3 && !(*used & (1u << ep)));
            *used |= 1u << ep;
            ++count;

            if (serial && iface == CP_USB_CDC_CONTROL) {
                assert((d[3] & 3) == TUSB_XFER_INTERRUPT);
                assert(d[2] == CP_USB_CDC_NOTIFY_IN && bytes == CP_USB_CDC_NOTIFY_SIZE && d[6]);
                ++notify;
            } else if (msc || serial) {
                assert((d[3] & 3) == TUSB_XFER_BULK && bytes == 64 && ep == 1);
            } else {
                assert(alt == 1 && (d[3] & 3) == TUSB_XFER_ISOCHRONOUS);
                if (d[2] == CP_USB_FEEDBACK_IN) {
                    assert(iface == CP_USB_AUDIO_PLAYBACK && bytes == 4);
                    assert((d[3] & 0x30) == TUSB_ISO_EP_ATT_EXPLICIT_FB);
                } else {
                    assert(bytes == CP_USB_AUDIO_PACKET && ep == 2);
                    assert(d[2] == (iface == CP_USB_AUDIO_PLAYBACK ? CP_USB_PLAYBACK_OUT : CP_USB_CAPTURE_IN));
                    assert((d[3] & 0x0c) == TUSB_ISO_EP_ATT_ASYNCHRONOUS);
                }
            }
        } else if (audio && d[1] == TUSB_DESC_CS_INTERFACE && iface >= CP_USB_AUDIO_PLAYBACK &&
                   d[2] == AUDIO_CS_AS_INTERFACE_FORMAT_TYPE) {
            assert(alt == 1 && d[0] == 6 && d[4] == 2 && d[5] == 16);
            ++formats;
        }
    }

    assert(count == expected && interfaces == (1u << cfg[4]) - 1);
    assert(in == (msc ? 2 : serial ? 6 : 12) && out == (audio ? 4 : 2));
    assert(alts == (audio ? (1u << CP_USB_AUDIO_CAPTURE) | (1u << CP_USB_AUDIO_PLAYBACK) : 0));
    assert(formats == (audio ? 2 : 0));
    assert(notify == (serial ? 1 : 0));

    uint8_t const* dev = tud_descriptor_device_cb();
    assert(dev[0] == 18 && dev[7] == 64 && dev[17] == 1);
    assert(dev[4] == (msc ? 0 : TUSB_CLASS_MISC));
    assert(le16(dev + 8) == 0xff00);
    return le16(dev + 10);
}

int main(void)
{
    unsigned serial_pid = check_config(CP_USB_MODE_SERIAL);
    unsigned storage_pid = check_config(CP_USB_MODE_STORAGE);
    unsigned audio_pid = check_config(CP_USB_MODE_AUDIO);
    assert(serial_pid == 0x0009); // Pangaea Desktop discovery contract
    assert(storage_pid == 0x000a && audio_pid == 0x000b);
    assert(tud_descriptor_string_cb(3, 0x0409)[0] == 0x0332);

    puts("Three USB profile descriptor checks passed");
    return 0;
}
