#ifndef USB_COMPOSITE_H
#define USB_COMPOSITE_H

#include "../core/usb_device.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct
{
    const USB_ClassDriver_t *drivers[3];
    void *contexts[3];
    uint8_t count;
} USB_Composite_t;

USB_Status_t USB_Composite_Init(USB_Composite_t *composite,
    const USB_ClassDriver_t *driver0, void *context0,
    const USB_ClassDriver_t *driver1, void *context1,
    const USB_ClassDriver_t *driver2, void *context2);
const USB_ClassDriver_t *USB_Composite_GetClassDriver(void);

#ifdef __cplusplus
}
#endif
#endif
