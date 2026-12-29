#include "tusb.h"
#include "usb_layout.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static bool storage;
bool usb_storage_mode(void) { return storage; }
void usb_serial_number(char out[25]) { memcpy(out, "1234567890ABCDEF12345678", 25); }

static unsigned le16(uint8_t const* p) { return p[0] | ((unsigned)p[1] << 8); }

static void check_config(bool msc)
{
    storage = msc;
    uint8_t const* cfg = tud_descriptor_configuration_cb(0);
    assert(cfg && cfg[0] == 9 && cfg[1] == TUSB_DESC_CONFIGURATION);
    assert(tud_descriptor_configuration_cb(1) == NULL);

    unsigned len = le16(cfg + 2);
    assert(len == (msc ? TUD_CONFIG_DESC_LEN + TUD_MSC_DESC_LEN
                       : TUD_CONFIG_DESC_LEN + CP_USB_CDC_DESC_LEN + CP_USB_AUDIO_DESC_LEN));
    assert(cfg[4] == (msc ? 1 : CP_USB_INTERFACES));

    unsigned iface = 255, alt = 0, expected = 0, count = 0;
    unsigned in = 0, out = 0, interfaces = 0, alts = 0, formats = 0;
    for (unsigned i = 9; i < len; i += cfg[i]) {
        uint8_t const* d = cfg + i;
        assert(d[0] >= 2 && i + d[0] <= len);

        if (d[1] == TUSB_DESC_INTERFACE) {
            assert(count == expected);
            iface = d[2]; alt = d[3]; expected = d[4]; count = 0;
            assert(iface < cfg[4] && alt <= 1);
            if (!alt) interfaces |= 1u << iface;
            else alts |= 1u << iface;
            if (!msc && iface == CP_USB_CDC_CONTROL) assert(!expected);
        } else if (d[1] == TUSB_DESC_ENDPOINT) {
            assert(d[0] >= 7 && iface != 255);
            unsigned ep = d[2] & 15, bytes = le16(d + 4);
            unsigned* used = d[2] & 128 ? &in : &out;
            assert(ep >= 1 && ep <= 3 && !(*used & (1u << ep)));
            *used |= 1u << ep;
            ++count;

            if (msc || iface == CP_USB_CDC_DATA) {
                assert((d[3] & 3) == TUSB_XFER_BULK && bytes == 64 && ep == 1);
            } else {
                assert(alt == 1 && (d[3] & 3) == TUSB_XFER_ISOCHRONOUS);
                if (d[2] == CP_USB_FEEDBACK_IN) {
                    assert(iface == CP_USB_AUDIO_PLAYBACK && bytes == 4);
                    assert((d[3] & 0x30) == TUSB_ISO_EP_ATT_EXPLICIT_FB);
                } else {
                    assert(bytes == CP_USB_AUDIO_PACKET && ep == 2);
                    assert(d[2] == (iface == CP_USB_AUDIO_PLAYBACK ? CP_USB_PLAYBACK_OUT : CP_USB_CAPTURE_IN));
                }
            }
        } else if (!msc && d[1] == TUSB_DESC_CS_INTERFACE && iface >= CP_USB_AUDIO_PLAYBACK &&
                   d[2] == AUDIO_CS_AS_INTERFACE_FORMAT_TYPE) {
            assert(alt == 1 && d[0] == 6 && d[4] == 2 && d[5] == 16);
            ++formats;
        }
    }

    assert(count == expected && interfaces == (1u << cfg[4]) - 1);
    assert(in == (msc ? 2 : 14) && out == (msc ? 2 : 6));
    assert(alts == (msc ? 0 : (1u << CP_USB_AUDIO_CAPTURE) | (1u << CP_USB_AUDIO_PLAYBACK)));
    assert(formats == (msc ? 0 : 2));

    uint8_t const* dev = tud_descriptor_device_cb();
    assert(dev[0] == 18 && dev[7] == 64 && dev[17] == 1);
    assert(dev[4] == (msc ? 0 : TUSB_CLASS_MISC));
}

int main(void)
{
    check_config(false);
    unsigned audio_pid = le16(tud_descriptor_device_cb() + 10);
    check_config(true);
    assert(audio_pid != le16(tud_descriptor_device_cb() + 10));
    assert(tud_descriptor_string_cb(3, 0x0409)[0] == 0x0332);

    puts("USB descriptor checks passed");
    return 0;
}
