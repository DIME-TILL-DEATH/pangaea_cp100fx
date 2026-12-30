#include "tusb.h"
#include "usb_layout.h"
#include <stdbool.h>
#include <string.h>

/* Three distinct USB product identities prevent host descriptor caching
 * across profiles. These are development PIDs under the legacy project
 * VID; production VID/PID assignment must be approved before release. */
#ifndef CP_USB_VID
#define CP_USB_VID 0xFF00
#endif
#ifndef CP_USB_PID_SERIAL
#define CP_USB_PID_SERIAL 0x0009
#endif
#ifndef CP_USB_PID_AUDIO
#define CP_USB_PID_AUDIO 0x000B
#endif
#ifndef CP_USB_PID_STORAGE
#define CP_USB_PID_STORAGE 0x000A
#endif

extern uint8_t usb_profile(void);
extern void usb_serial_number(char out[25]);

static const tusb_desc_device_t serial_device = {
    .bLength = sizeof(tusb_desc_device_t),
    .bDescriptorType = TUSB_DESC_DEVICE,
    .bcdUSB = 0x0200,
    .bDeviceClass = TUSB_CLASS_MISC,
    .bDeviceSubClass = MISC_SUBCLASS_COMMON,
    .bDeviceProtocol = MISC_PROTOCOL_IAD,
    .bMaxPacketSize0 = CFG_TUD_ENDPOINT0_SIZE,
    .idVendor = CP_USB_VID,
    .idProduct = CP_USB_PID_SERIAL,
    .bcdDevice = 0x0101,
    .iManufacturer = 1, .iProduct = 2, .iSerialNumber = 3,
    .bNumConfigurations = 1
};
static const tusb_desc_device_t audio_device = {
    .bLength = sizeof(tusb_desc_device_t),
    .bDescriptorType = TUSB_DESC_DEVICE,
    .bcdUSB = 0x0200,
    .bDeviceClass = TUSB_CLASS_MISC,
    .bDeviceSubClass = MISC_SUBCLASS_COMMON,
    .bDeviceProtocol = MISC_PROTOCOL_IAD,
    .bMaxPacketSize0 = CFG_TUD_ENDPOINT0_SIZE,
    .idVendor = CP_USB_VID,
    .idProduct = CP_USB_PID_AUDIO,
    .bcdDevice = 0x0100,
    .iManufacturer = 1, .iProduct = 5, .iSerialNumber = 3,
    .bNumConfigurations = 1
};
static const tusb_desc_device_t storage_device = {
    .bLength = sizeof(tusb_desc_device_t),
    .bDescriptorType = TUSB_DESC_DEVICE,
    .bcdUSB = 0x0200,
    .bMaxPacketSize0 = CFG_TUD_ENDPOINT0_SIZE,
    .idVendor = CP_USB_VID,
    .idProduct = CP_USB_PID_STORAGE,
    .bcdDevice = 0x0100,
    .iManufacturer = 1, .iProduct = 6, .iSerialNumber = 3,
    .bNumConfigurations = 1
};

// Use the upstream CDC ACM template including Interrupt IN notification.
#define SERIAL_CONFIG_LEN (TUD_CONFIG_DESC_LEN + TUD_CDC_DESC_LEN)
static const uint8_t serial_config[] = {
    TUD_CONFIG_DESCRIPTOR(1, 2, 0, SERIAL_CONFIG_LEN, TUSB_DESC_CONFIG_ATT_SELF_POWERED, 100),
    TUD_CDC_DESCRIPTOR(CP_USB_CDC_CONTROL, 4, CP_USB_CDC_NOTIFY_IN, CP_USB_CDC_NOTIFY_SIZE,
                       CP_USB_CDC_OUT, CP_USB_CDC_IN, 64)
};

#define STEREO_CHANNELS (AUDIO_CHANNEL_CONFIG_FRONT_LEFT | AUDIO_CHANNEL_CONFIG_FRONT_RIGHT)
#define ISO_ASYNC (TUSB_XFER_ISOCHRONOUS | TUSB_ISO_EP_ATT_ASYNCHRONOUS | TUSB_ISO_EP_ATT_DATA)
#define AS_FORMAT(terminal) \
    TUD_AUDIO_DESC_CS_AS_INT(terminal, 0, AUDIO_FORMAT_TYPE_I, AUDIO_DATA_FORMAT_TYPE_I_PCM, CP_USB_CHANNELS, STEREO_CHANNELS, 0), \
    TUD_AUDIO_DESC_TYPE_I_FORMAT(CP_USB_SAMPLE_BYTES, 16)
#define AUDIO_DATA_EP(ep) \
    TUD_AUDIO_DESC_STD_AS_ISO_EP(ep, ISO_ASYNC, CP_USB_AUDIO_PACKET, 1), \
    TUD_AUDIO_DESC_CS_AS_ISO_EP(AUDIO_CS_AS_ISO_DATA_EP_ATT_NON_MAX_PACKETS_OK, 0, 0, 0)

#define AUDIO_CONFIG_LEN (TUD_CONFIG_DESC_LEN + CP_USB_AUDIO_DESC_LEN)
static const uint8_t audio_config[] = {
    TUD_CONFIG_DESCRIPTOR(1, CP_USB_INTERFACES, 0, AUDIO_CONFIG_LEN, TUSB_DESC_CONFIG_ATT_SELF_POWERED, 100),

    TUD_AUDIO_DESC_IAD(CP_USB_AUDIO_CONTROL, 3, 5),
    TUD_AUDIO_DESC_STD_AC(CP_USB_AUDIO_CONTROL, 0, 5),
    TUD_AUDIO_DESC_CS_AC(0x0200, AUDIO_FUNC_IO_BOX, CP_USB_AC_ENTITIES_LEN, 0),
    /* Fixed internal 48 kHz clock; frequency and validity read-only. */
    TUD_AUDIO_DESC_CLK_SRC(CP_USB_CLOCK_ID, 1, 5, 0, 0),
    TUD_AUDIO_DESC_INPUT_TERM(CP_USB_PLAYBACK_IT, AUDIO_TERM_TYPE_USB_STREAMING, 0, CP_USB_CLOCK_ID, 2, STEREO_CHANNELS, 0, 0, 0),
    TUD_AUDIO_DESC_OUTPUT_TERM(CP_USB_PLAYBACK_OT, AUDIO_TERM_TYPE_OUT_GENERIC_SPEAKER, 0, CP_USB_PLAYBACK_IT, CP_USB_CLOCK_ID, 0, 0),
    TUD_AUDIO_DESC_INPUT_TERM(CP_USB_CAPTURE_IT, AUDIO_TERM_TYPE_IN_GENERIC_MIC, 0, CP_USB_CLOCK_ID, 2, STEREO_CHANNELS, 0, 0, 0),
    TUD_AUDIO_DESC_OUTPUT_TERM(CP_USB_CAPTURE_OT, AUDIO_TERM_TYPE_USB_STREAMING, 0, CP_USB_CAPTURE_IT, CP_USB_CLOCK_ID, 0, 0),

    TUD_AUDIO_DESC_STD_AS_INT(CP_USB_AUDIO_PLAYBACK, 0, 0, 7),
    TUD_AUDIO_DESC_STD_AS_INT(CP_USB_AUDIO_PLAYBACK, 1, 2, 7),
    AS_FORMAT(CP_USB_PLAYBACK_IT),
    AUDIO_DATA_EP(CP_USB_PLAYBACK_OUT),
    TUD_AUDIO_DESC_STD_AS_ISO_FB_EP(CP_USB_FEEDBACK_IN, 4, 1),

    TUD_AUDIO_DESC_STD_AS_INT(CP_USB_AUDIO_CAPTURE, 0, 0, 8),
    TUD_AUDIO_DESC_STD_AS_INT(CP_USB_AUDIO_CAPTURE, 1, 1, 8),
    AS_FORMAT(CP_USB_CAPTURE_OT),
    AUDIO_DATA_EP(CP_USB_CAPTURE_IN)
};
static const uint8_t storage_config[] = {
    TUD_CONFIG_DESCRIPTOR(1, 1, 0, TUD_CONFIG_DESC_LEN + TUD_MSC_DESC_LEN, TUSB_DESC_CONFIG_ATT_SELF_POWERED, 100),
    TUD_MSC_DESCRIPTOR(0, 6, CP_USB_MSC_OUT, CP_USB_MSC_IN, 64)
};
_Static_assert(CP_USB_CDC_DESC_LEN == TUD_CDC_DESC_LEN, "CDC template length");
_Static_assert(sizeof serial_config == SERIAL_CONFIG_LEN, "CDC configuration length");
_Static_assert(sizeof audio_config == AUDIO_CONFIG_LEN, "Audio configuration length");
_Static_assert(sizeof storage_config == TUD_CONFIG_DESC_LEN + TUD_MSC_DESC_LEN, "MSC configuration length");
_Static_assert(CP_USB_AUDIO_PACKET == 196, "48 kHz stereo PCM16 packet");

uint8_t const* tud_descriptor_device_cb(void)
{
    switch (usb_profile()) {
    case CP_USB_MODE_SERIAL: return (uint8_t const*)&serial_device;
    case CP_USB_MODE_STORAGE: return (uint8_t const*)&storage_device;
    case CP_USB_MODE_AUDIO: return (uint8_t const*)&audio_device;
    default: return NULL;
    }
}

uint8_t const* tud_descriptor_configuration_cb(uint8_t index)
{
    if (index != 0) return NULL;
    switch (usb_profile()) {
    case CP_USB_MODE_SERIAL: return serial_config;
    case CP_USB_MODE_STORAGE: return storage_config;
    case CP_USB_MODE_AUDIO: return audio_config;
    default: return NULL;
    }
}

uint16_t const* tud_descriptor_string_cb(uint8_t index, uint16_t langid)
{
    (void)langid;
    static uint16_t result[33];
    static const char* const names[] = {NULL, "AMT Electronics", "CP100FX Serial", NULL,
                                      "CP100FX Serial", "CP100FX Audio", "CP100FX Storage",
                                      "CP100FX Playback", "CP100FX Capture"};
    char serial[25];
    if (index == 0) {
        result[0] = 0x0304;
        result[1] = 0x0409;
        return result;
    }

    if (index >= sizeof names / sizeof names[0]) return NULL;
    const char* str = names[index];
    if (index == 3) {
        usb_serial_number(serial);
        str = serial;
    }
    size_t n = strlen(str);
    if (n > 32) n = 32;
    for (size_t i = 0; i < n; ++i) result[i + 1] = (uint8_t)str[i];
    result[0] = (uint16_t)(0x0300 | (2 * n + 2));
    return result;
}
