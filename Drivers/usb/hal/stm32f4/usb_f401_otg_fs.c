/**
 * @file usb_f401_otg_fs.c
 * @brief Safe placeholder for the STM32F401 OTG FS controller backend.
 *
 * The F401 uses a Synopsys OTG FS core with endpoint FIFOs, not the G4 PMA
 * USB peripheral. Do not reuse the STM32G431 backend on this MCU.
 *
 * Enumeration support is intentionally disabled until the OTG FS FIFO,
 * RX-status, endpoint and IRQ state machine is implemented and verified.
 */
#include "usb_f401_otg_fs.h"

static USB_Status_t USB_F401_Unsupported(void *context)
{
    (void)context;
    return USB_STATUS_UNSUPPORTED;
}

static void USB_F401_Deinit(void *context) { (void)context; }
static void USB_F401_Disconnect(void *context) { (void)context; }

static USB_Status_t USB_F401_SetAddress(void *context, uint8_t address)
{
    (void)context; (void)address;
    return USB_STATUS_UNSUPPORTED;
}

static USB_Status_t USB_F401_EndpointOpen(void *context, uint8_t address,
    USB_EndpointType_t type, uint16_t mps, uint8_t interval)
{
    (void)context; (void)address; (void)type; (void)mps; (void)interval;
    return USB_STATUS_UNSUPPORTED;
}

static USB_Status_t USB_F401_EndpointClose(void *context, uint8_t address)
{
    (void)context; (void)address;
    return USB_STATUS_UNSUPPORTED;
}

static USB_Status_t USB_F401_TransferSubmit(void *context, uint8_t address,
    uint8_t *buffer, uint16_t length)
{
    (void)context; (void)address; (void)buffer; (void)length;
    return USB_STATUS_UNSUPPORTED;
}

static USB_Status_t USB_F401_EndpointStall(void *context, uint8_t address)
{
    (void)context; (void)address;
    return USB_STATUS_UNSUPPORTED;
}

static USB_Status_t USB_F401_EndpointClearStall(void *context, uint8_t address)
{
    (void)context; (void)address;
    return USB_STATUS_UNSUPPORTED;
}

static void USB_F401_IRQHandler(void *context) { (void)context; }

static USB_Status_t USB_F401_TransferCancel(void *context, uint8_t address)
{
    (void)context; (void)address;
    return USB_STATUS_UNSUPPORTED;
}

static const USB_HAL_Driver_t g_usb_f401_driver =
{
    USB_F401_Unsupported,
    USB_F401_Deinit,
    USB_F401_Unsupported,
    USB_F401_Disconnect,
    USB_F401_SetAddress,
    USB_F401_EndpointOpen,
    USB_F401_EndpointClose,
    USB_F401_TransferSubmit,
    USB_F401_EndpointStall,
    USB_F401_EndpointClearStall,
    USB_F401_IRQHandler,
    USB_F401_TransferCancel
};

const USB_HAL_Driver_t *USB_F401_OTG_FS_GetDriver(void)
{
    return &g_usb_f401_driver;
}
