#pragma once

/* Three mutually exclusive profiles, chosen before USB attachment.
 * Keep the legacy menu IDs for CDC and MSC. Endpoint addresses can
 * be reused across profiles, never within the same configuration. */
#define CP_USB_MODE_SERIAL      0
#define CP_USB_MODE_STORAGE     1
#define CP_USB_MODE_AUDIO       2
#define CP_USB_RATE             48000u
#define CP_USB_CHANNELS         2u
#define CP_USB_SAMPLE_BYTES     2u
#define CP_USB_FRAMES_PER_MS    48u
#define CP_USB_AUDIO_PACKET     (49u * CP_USB_CHANNELS * CP_USB_SAMPLE_BYTES)
#define CP_USB_CDC_IN           0x81
#define CP_USB_CDC_OUT          0x01
#define CP_USB_CDC_NOTIFY_IN    0x82
#define CP_USB_CDC_NOTIFY_SIZE  16
#define CP_USB_CAPTURE_IN       0x82
#define CP_USB_PLAYBACK_OUT     0x02
#define CP_USB_FEEDBACK_IN      0x83
#define CP_USB_MSC_IN           0x81
#define CP_USB_MSC_OUT          0x01

#define CP_USB_CDC_CONTROL      0
#define CP_USB_CDC_DATA         1
#define CP_USB_AUDIO_CONTROL    0
#define CP_USB_AUDIO_PLAYBACK   1
#define CP_USB_AUDIO_CAPTURE    2
#define CP_USB_INTERFACES       3 /* maximum across profiles */

#define CP_USB_CLOCK_ID         4
#define CP_USB_PLAYBACK_IT      1
#define CP_USB_PLAYBACK_OT      3
#define CP_USB_CAPTURE_IT       0x11
#define CP_USB_CAPTURE_OT       0x13

/* IAD + AC header + clock + 4 terminals; two AS alt0/1 streams,
 * one explicit feedback endpoint on playback. */
#define CP_USB_AC_ENTITIES_LEN  (8 + 17 + 12 + 17 + 12)
#define CP_USB_AUDIO_DESC_LEN   (8 + 9 + 9 + CP_USB_AC_ENTITIES_LEN + \
                                 9 + 9 + 16 + 6 + 7 + 8 + 7 + \
                                 9 + 9 + 16 + 6 + 7 + 8)
#define CP_USB_CDC_DESC_LEN     (8 + 9 + 5 + 5 + 4 + 5 + 7 + 9 + 7 + 7)
