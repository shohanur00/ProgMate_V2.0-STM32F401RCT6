#ifndef USB_DEVICE_APP_H
#define USB_DEVICE_APP_H

#include "core/usb_types.h"

#ifdef __cplusplus
extern "C" {
#endif

USB_Status_t USB_DeviceApp_Init(void);
void USB_DeviceApp_Poll(void);
USB_Status_t USB_DeviceApp_Transmit(const uint8_t *data, uint16_t length);
USB_Status_t USB_DeviceApp_HIDReadReport(uint8_t *report,
    uint16_t capacity, uint16_t *length);
USB_Status_t USB_DeviceApp_HIDSendReport(const uint8_t *report,
    uint16_t length);

#ifdef __cplusplus
}
#endif
#endif /* USB_DEVICE_APP_H */
