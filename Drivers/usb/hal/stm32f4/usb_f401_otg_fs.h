#ifndef USB_F401_OTG_FS_H
#define USB_F401_OTG_FS_H

#include "../usb_hal.h"

#ifdef __cplusplus
extern "C" {
#endif

/* STM32F401 OTG_FS device-mode backend, internal full-speed PHY, FIFO mode. */
const USB_HAL_Driver_t *USB_F401_OTG_FS_GetDriver(void);
void USB_F401_OTG_FS_DebugPoll(void);

#ifdef __cplusplus
}
#endif

#endif /* USB_F401_OTG_FS_H */
