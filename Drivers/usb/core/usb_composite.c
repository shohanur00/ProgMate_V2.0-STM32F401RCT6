#include "usb_composite.h"

#include <stddef.h>
#include <string.h>

static USB_Status_t USB_Composite_ClassInit(void *context)
{
    USB_Composite_t *composite = (USB_Composite_t *)context;
    uint8_t i;
    if (composite == NULL) return USB_STATUS_INVALID_PARAM;
    for (i = 0U; i < composite->count; ++i)
    {
        USB_Status_t status = composite->drivers[i]->init(
            composite->contexts[i]);
        if (status != USB_STATUS_OK)
        {
            while (i > 0U)
            {
                --i;
                composite->drivers[i]->deinit(composite->contexts[i]);
            }
            return status;
        }
    }
    return USB_STATUS_OK;
}

static void USB_Composite_ClassDeinit(void *context)
{
    USB_Composite_t *composite = (USB_Composite_t *)context;
    uint8_t i;
    if (composite == NULL) return;
    for (i = composite->count; i > 0U; --i)
        composite->drivers[i - 1U]->deinit(composite->contexts[i - 1U]);
}

static USB_Status_t USB_Composite_OnEvent(void *context,
    const USB_Event_t *event)
{
    USB_Composite_t *composite = (USB_Composite_t *)context;
    USB_Status_t result = USB_STATUS_OK;
    uint8_t i;
    if ((composite == NULL) || (event == NULL))
        return USB_STATUS_INVALID_PARAM;
    for (i = 0U; i < composite->count; ++i)
    {
        USB_Status_t status = composite->drivers[i]->on_event(
            composite->contexts[i], event);
        if ((status != USB_STATUS_OK) &&
            (status != USB_STATUS_UNSUPPORTED) &&
            (result == USB_STATUS_OK))
            result = status;
    }
    return result;
}

static const USB_ClassDriver_t g_composite_driver =
{
    USB_Composite_ClassInit,
    USB_Composite_ClassDeinit,
    USB_Composite_OnEvent
};

USB_Status_t USB_Composite_Init(USB_Composite_t *composite,
    const USB_ClassDriver_t *driver0, void *context0,
    const USB_ClassDriver_t *driver1, void *context1,
    const USB_ClassDriver_t *driver2, void *context2)
{
    if ((composite == NULL) || (driver0 == NULL) || (context0 == NULL) ||
        (driver1 == NULL) || (context1 == NULL) ||
        (driver2 == NULL) || (context2 == NULL) ||
        (driver0->init == NULL) || (driver0->deinit == NULL) ||
        (driver0->on_event == NULL) || (driver1->init == NULL) ||
        (driver1->deinit == NULL) || (driver1->on_event == NULL) ||
        (driver2->init == NULL) || (driver2->deinit == NULL) ||
        (driver2->on_event == NULL))
        return USB_STATUS_INVALID_PARAM;
    (void)memset(composite, 0, sizeof(*composite));
    composite->drivers[0] = driver0;
    composite->contexts[0] = context0;
    composite->drivers[1] = driver1;
    composite->contexts[1] = context1;
    composite->drivers[2] = driver2;
    composite->contexts[2] = context2;
    composite->count = 3U;
    return USB_STATUS_OK;
}

const USB_ClassDriver_t *USB_Composite_GetClassDriver(void)
{
    return &g_composite_driver;
}
