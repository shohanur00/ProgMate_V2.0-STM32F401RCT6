/**
 * @file usb_f401_otg_fs.h
 * @brief STM32F401 OTG FS backend interface.
 */
#ifndef USB_F401_OTG_FS_H
#define USB_F401_OTG_FS_H

#include "../usb_hal.h"

#ifdef __cplusplus
extern "C" {
#endif

const USB_HAL_Driver_t *USB_F401_OTG_FS_GetDriver(void);

#ifdef __cplusplus
}
#endif
#endif
