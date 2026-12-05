#include "hid_generic.h"
#include <stddef.h>
#include <string.h>

static USB_Status_t HID_Generic_ArmRx(HID_Generic_t *hid)
{
    USB_Status_t status;
    if ((hid == NULL) || (hid->device == NULL) ||
        (hid->configured == 0U) || (hid->out_open == 0U))
        return USB_STATUS_NOT_INITIALIZED;
    if ((hid->rx_armed != 0U) || (hid->rx_pending != 0U))
        return USB_STATUS_BUSY;
    status = USB_Endpoint_Transfer(hid->device, HID_GENERIC_EP_OUT,
        hid->rx_report, HID_GENERIC_REPORT_SIZE);
    if (status == USB_STATUS_OK) hid->rx_armed = 1U;
    return status;
}

static USB_Status_t HID_Generic_Init(void *context)
{
    HID_Generic_t *hid = (HID_Generic_t *)context;
    if (hid == NULL) return USB_STATUS_INVALID_PARAM;
    hid->configured = 0U;
    hid->in_open = 0U;
    hid->out_open = 0U;
    hid->rx_armed = 0U;
    hid->rx_pending = 0U;
    hid->tx_busy = 0U;
    hid->idle_rate = 0U;
    return USB_STATUS_OK;
}

static void HID_Generic_Deinit(void *context)
{
    HID_Generic_t *hid = (HID_Generic_t *)context;
    if (hid == NULL) return;
    hid->configured = 0U;
    hid->in_open = 0U;
    hid->out_open = 0U;
    hid->rx_armed = 0U;
    hid->rx_pending = 0U;
    hid->tx_busy = 0U;
}

static USB_Status_t HID_Generic_OnEvent(void *context,
    const USB_Event_t *event)
{
    HID_Generic_t *hid = (HID_Generic_t *)context;
    if ((hid == NULL) || (event == NULL))
        return USB_STATUS_INVALID_PARAM;
    if (event->type == USB_EVENT_BUS_RESET)
    {
        hid->configured = 0U;
        hid->in_open = 0U;
        hid->out_open = 0U;
        hid->rx_armed = 0U;
        hid->rx_pending = 0U;
        hid->tx_busy = 0U;
        return USB_STATUS_OK;
    }
    if ((event->type == USB_EVENT_DATA_OUT) &&
        (event->endpoint_address == HID_GENERIC_EP_OUT))
    {
        hid->rx_armed = 0U;
        if ((event->data_length != HID_GENERIC_REPORT_SIZE) ||
            (hid->rx_pending != 0U))
            return USB_STATUS_ERROR;
        hid->rx_pending = 1U;
        return USB_STATUS_OK;
    }
    if ((event->type == USB_EVENT_DATA_IN) &&
        (event->endpoint_address == HID_GENERIC_EP_IN))
    {
        hid->tx_busy = 0U;
        return USB_STATUS_OK;
    }
    return USB_STATUS_OK;
}

static const USB_ClassDriver_t g_hid_driver = {
    HID_Generic_Init, HID_Generic_Deinit, HID_Generic_OnEvent
};

void HID_Generic_ContextInit(HID_Generic_t *hid)
{
    if (hid != NULL) (void)memset(hid, 0, sizeof(*hid));
}

const USB_ClassDriver_t *HID_Generic_GetClassDriver(void)
{
    return &g_hid_driver;
}

USB_Status_t HID_Generic_BindDevice(HID_Generic_t *hid,
    USB_Device_t *device)
{
    if ((hid == NULL) || (device == NULL))
        return USB_STATUS_INVALID_PARAM;
    hid->device = device;
    return USB_STATUS_OK;
}

USB_Status_t HID_Generic_SetConfiguration(void *context,
    uint8_t configuration)
{
    HID_Generic_t *hid = (HID_Generic_t *)context;
    USB_Status_t status;
    if ((hid == NULL) || (hid->device == NULL))
        return USB_STATUS_INVALID_PARAM;
    if (configuration == 0U)
    {
        if (hid->in_open != 0U)
        {
            status = USB_Endpoint_Close(hid->device, HID_GENERIC_EP_IN);
            if (status != USB_STATUS_OK) return status;
            hid->in_open = 0U;
        }
        if (hid->out_open != 0U)
        {
            status = USB_Endpoint_Close(hid->device, HID_GENERIC_EP_OUT);
            if (status != USB_STATUS_OK) return status;
            hid->out_open = 0U;
        }
        hid->configured = 0U;
        hid->rx_armed = 0U;
        hid->rx_pending = 0U;
        hid->tx_busy = 0U;
        return USB_STATUS_OK;
    }
    if (configuration != 1U) return USB_STATUS_UNSUPPORTED;
    if (hid->configured != 0U) return USB_STATUS_OK;

    status = USB_Endpoint_Open(hid->device, HID_GENERIC_EP_OUT,
        USB_ENDPOINT_INTERRUPT, HID_GENERIC_REPORT_SIZE, 1U);
    if (status != USB_STATUS_OK) return status;
    hid->out_open = 1U;
    status = USB_Endpoint_Open(hid->device, HID_GENERIC_EP_IN,
        USB_ENDPOINT_INTERRUPT, HID_GENERIC_REPORT_SIZE, 1U);
    if (status != USB_STATUS_OK)
    {
        (void)USB_Endpoint_Close(hid->device, HID_GENERIC_EP_OUT);
        hid->out_open = 0U;
        return status;
    }
    hid->in_open = 1U;
    hid->configured = 1U;
    status = HID_Generic_ArmRx(hid);
    if (status == USB_STATUS_OK) return status;
    (void)HID_Generic_SetConfiguration(hid, 0U);
    return status;
}

USB_Status_t HID_Generic_SetupRequest(void *context,
    const USB_SetupPacket_t *setup)
{
    HID_Generic_t *hid = (HID_Generic_t *)context;
    if ((hid == NULL) || (setup == NULL))
        return USB_STATUS_INVALID_PARAM;
    if ((setup->wIndex != HID_GENERIC_INTERFACE) ||
        (setup->wLength != 0U))
        return USB_STATUS_UNSUPPORTED;
    if ((setup->bmRequestType == 0x21U) &&
        (setup->bRequest == 0x0AU))
    {
        hid->idle_rate = (uint8_t)(setup->wValue >> 8U);
        return USB_STATUS_OK;
    }
    return USB_STATUS_UNSUPPORTED;
}

USB_Status_t HID_Generic_ControlInPrepare(void *context,
    const USB_SetupPacket_t *setup, const uint8_t **buffer,
    uint16_t *length)
{
    static uint8_t idle_response;
    HID_Generic_t *hid = (HID_Generic_t *)context;
    if ((hid == NULL) || (setup == NULL) ||
        (buffer == NULL) || (length == NULL))
        return USB_STATUS_INVALID_PARAM;
    if ((setup->bmRequestType != 0xA1U) ||
        (setup->bRequest != 0x02U) ||
        (setup->wValue != 0U) ||
        (setup->wIndex != HID_GENERIC_INTERFACE) ||
        (setup->wLength != 1U))
        return USB_STATUS_UNSUPPORTED;
    idle_response = hid->idle_rate;
    *buffer = &idle_response;
    *length = 1U;
    return USB_STATUS_OK;
}

USB_Status_t HID_Generic_ReadReport(HID_Generic_t *hid,
    uint8_t *report, uint16_t capacity, uint16_t *length)
{
    if ((hid == NULL) || (report == NULL) || (length == NULL))
        return USB_STATUS_INVALID_PARAM;
    if (hid->rx_pending == 0U) return USB_STATUS_BUSY;
    if (capacity < HID_GENERIC_REPORT_SIZE)
        return USB_STATUS_INVALID_PARAM;
    (void)memcpy(report, hid->rx_report, HID_GENERIC_REPORT_SIZE);
    *length = HID_GENERIC_REPORT_SIZE;
    hid->rx_pending = 0U;
    return HID_Generic_ArmRx(hid);
}

USB_Status_t HID_Generic_SendReport(HID_Generic_t *hid,
    const uint8_t *report, uint16_t length)
{
    USB_Status_t status;
    if ((hid == NULL) || (report == NULL) ||
        (length != HID_GENERIC_REPORT_SIZE))
        return USB_STATUS_INVALID_PARAM;
    if ((hid->configured == 0U) || (hid->in_open == 0U) ||
        (hid->device == NULL))
        return USB_STATUS_NOT_INITIALIZED;
    if (hid->tx_busy != 0U) return USB_STATUS_BUSY;
    (void)memcpy(hid->tx_report, report, HID_GENERIC_REPORT_SIZE);
    hid->tx_busy = 1U;
    status = USB_Endpoint_Transfer(hid->device, HID_GENERIC_EP_IN,
        hid->tx_report, HID_GENERIC_REPORT_SIZE);
    if (status != USB_STATUS_OK) hid->tx_busy = 0U;
    return status;
}

void HID_Generic_Poll(HID_Generic_t *hid)
{
    if ((hid == NULL) || (hid->configured == 0U)) return;
    if ((hid->rx_armed == 0U) && (hid->rx_pending == 0U))
        (void)HID_Generic_ArmRx(hid);
}
