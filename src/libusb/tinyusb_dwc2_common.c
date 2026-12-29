#include "stm32f4xx.h"
/* Compatibility with the older SDK CMSIS headers, no HAL dependency. */
#ifndef USB_OTG_FS_MAX_IN_ENDPOINTS
#define USB_OTG_FS_MAX_IN_ENDPOINTS 4
#endif
#ifndef USB_OTG_FS_TOTAL_FIFO_SIZE
#define USB_OTG_FS_TOTAL_FIFO_SIZE 1280
#endif
#ifndef USB_OTG_HS_MAX_IN_ENDPOINTS
#define USB_OTG_HS_MAX_IN_ENDPOINTS 6
#endif
#ifndef USB_OTG_HS_TOTAL_FIFO_SIZE
#define USB_OTG_HS_TOTAL_FIFO_SIZE 4096
#endif
/* Compile just this upstream TinyUSB unit with our SDK make rules. */
#include "portable/synopsys/dwc2/dwc2_common.c"
