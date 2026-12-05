#ifndef HID_GENERIC_H
#define HID_GENERIC_H
#include <stdint.h>
#include "../usb_class.h"
#include "../../core/usb_device.h"
#ifdef __cplusplus
extern "C" {
#endif
#define HID_GENERIC_INTERFACE 2U
#define HID_GENERIC_EP_OUT 0x01U
#define HID_GENERIC_EP_IN 0x81U
#define HID_GENERIC_REPORT_SIZE 64U
typedef struct {
    USB_Device_t *device;
    volatile uint8_t configured;
    uint8_t in_open;
    uint8_t out_open;
    volatile uint8_t rx_armed;
    volatile uint8_t rx_pending;
    volatile uint8_t tx_busy;
    uint8_t idle_rate;
    uint8_t rx_report[HID_GENERIC_REPORT_SIZE];
    uint8_t tx_report[HID_GENERIC_REPORT_SIZE];
} HID_Generic_t;
void HID_Generic_ContextInit(HID_Generic_t *hid);
const USB_ClassDriver_t *HID_Generic_GetClassDriver(void);
USB_Status_t HID_Generic_BindDevice(HID_Generic_t *hid, USB_Device_t *device);
USB_Status_t HID_Generic_SetConfiguration(void *context, uint8_t configuration);
USB_Status_t HID_Generic_SetupRequest(void *context, const USB_SetupPacket_t *setup);
USB_Status_t HID_Generic_ControlInPrepare(void *context,
    const USB_SetupPacket_t *setup, const uint8_t **buffer, uint16_t *length);
USB_Status_t HID_Generic_ReadReport(HID_Generic_t *hid,
    uint8_t *report, uint16_t capacity, uint16_t *length);
USB_Status_t HID_Generic_SendReport(HID_Generic_t *hid,
    const uint8_t *report, uint16_t length);
void HID_Generic_Poll(HID_Generic_t *hid);
#ifdef __cplusplus
}
#endif
#endif
