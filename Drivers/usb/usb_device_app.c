/**
 * @file usb_device_app.c
 * @brief ProgMate CDC, HID and MSC composite USB device for STM32F401RCT6.
 */
#include "usb_device_app.h"

#include <string.h>

#include "core/usb_core.h"
#include "core/usb_composite.h"
#include "class/cdc/cdc_acm.h"
#include "class/cdc/cdc_descriptors.h"
#include "class/msc/msc_bot.h"
#include "class/msc/msc_scsi.h"
#include "class/hid/hid_generic.h"
#include "../storage/ram/storage_ram.h"
#include "hal/stm32f4/usb_f401_otg_fs.h"
#include "app/usb_command_app.h"
#include "app/usb_command_cdc.h"
#include "version_config.h"

/*
 * Temporary USB test identity only. VID 0xFFFF is reserved and MUST be
 * replaced by a legitimately assigned VID/PID before product distribution.
 * CDC interface class descriptors allow host enumeration during bench tests.
 */
#ifndef PROGMATE_USB_VID
#define PROGMATE_USB_VID 0xFFFFU
#endif
#ifndef PROGMATE_USB_PID
#define PROGMATE_USB_PID 0x0001U
#endif

static USB_Device_t g_usb_device;
static CDC_ACM_t g_usb_cdc;
static USB_CommandApp_t g_usb_command_app;
static USB_CommandCdc_t g_usb_command_bridge;
static USB_Composite_t g_usb_composite;
static HID_Generic_t g_usb_hid;
static MscBot_t g_usb_msc_bot;
static MscScsi_t g_usb_msc_scsi;
static Storage_t g_usb_msc_storage;
static Storage_RamContext_t g_usb_msc_ram_context;
static uint8_t g_usb_msc_ram[4096U];

static char g_usb_serial[25];
static CDC_DescriptorIdentity_t g_usb_identity =
{
    (uint16_t)PROGMATE_USB_VID,
    (uint16_t)PROGMATE_USB_PID,
    0x0100U,
    "ProgMate",
    "ProgMate",
    g_usb_serial
};

static USB_Status_t USB_DeviceApp_SetupRequest(
    void *context, const USB_SetupPacket_t *setup)
{
    (void)context;
    if (setup == NULL) return USB_STATUS_INVALID_PARAM;
    if ((setup->wIndex & 0x00FFU) == CDC_ACM_CONTROL_INTERFACE)
        return CDC_ACM_SetupRequest(&g_usb_cdc, setup);
    if ((setup->wIndex & 0x00FFU) == HID_GENERIC_INTERFACE)
        return HID_Generic_SetupRequest(&g_usb_hid, setup);
    if ((setup->wIndex & 0x00FFU) == MSC_BOT_INTERFACE)
        return MscBot_SetupRequest(&g_usb_msc_bot, setup);
    return USB_STATUS_UNSUPPORTED;
}

static USB_Status_t USB_DeviceApp_ControlInPrepare(
    void *context, const USB_SetupPacket_t *setup,
    const uint8_t **buffer, uint16_t *length)
{
    (void)context;
    if ((setup != NULL) &&
        ((setup->wIndex & 0x00FFU) == HID_GENERIC_INTERFACE))
        return HID_Generic_ControlInPrepare(&g_usb_hid, setup, buffer, length);
    if ((setup != NULL) &&
        ((setup->wIndex & 0x00FFU) == MSC_BOT_INTERFACE))
        return MscBot_ControlInPrepare(&g_usb_msc_bot, setup, buffer, length);
    return CDC_ACM_ControlInPrepare(&g_usb_cdc, setup, buffer, length);
}

static USB_Status_t USB_DeviceApp_ControlOutPrepare(
    void *context, const USB_SetupPacket_t *setup,
    uint8_t **buffer, uint16_t *capacity)
{
    (void)context;
    return CDC_ACM_ControlOutPrepare(&g_usb_cdc, setup, buffer, capacity);
}

static USB_Status_t USB_DeviceApp_ControlOutComplete(
    void *context, const USB_SetupPacket_t *setup,
    const uint8_t *data, uint16_t length)
{
    (void)context;
    return CDC_ACM_ControlOutComplete(&g_usb_cdc, setup, data, length);
}

static USB_Status_t USB_DeviceApp_SetConfiguration(
    void *context, uint8_t configuration)
{
    USB_Status_t status;
    (void)context;
    status = CDC_ACM_SetConfiguration(&g_usb_cdc, configuration);
    if (status != USB_STATUS_OK) return status;
    status = HID_Generic_SetConfiguration(&g_usb_hid, configuration);
    if (status != USB_STATUS_OK)
    {
        (void)CDC_ACM_SetConfiguration(&g_usb_cdc, 0U);
        return status;
    }
    status = MscBot_SetConfiguration(&g_usb_msc_bot, configuration);
    if (status != USB_STATUS_OK)
    {
        (void)MscBot_SetConfiguration(&g_usb_msc_bot, 0U);
        (void)HID_Generic_SetConfiguration(&g_usb_hid, 0U);
        (void)CDC_ACM_SetConfiguration(&g_usb_cdc, 0U);
        return status;
    }
    return USB_STATUS_OK;
}

static void USB_DeviceApp_BuildUniqueSerial(void)
{
    static const char hex[] = "0123456789ABCDEF";
    const volatile uint32_t *uid =
        (const volatile uint32_t *)0x1FFF7A10UL;
    uint32_t word;

    for (uint32_t i = 0U; i < 3U; ++i)
    {
        word = uid[i];
        for (uint32_t nibble = 0U; nibble < 8U; ++nibble)
        {
            uint32_t shift = 28U - (nibble * 4U);
            g_usb_serial[(i * 8U) + nibble] =
                hex[(word >> shift) & 0x0FUL];
        }
    }
    g_usb_serial[24] = '\0';
}

USB_Status_t USB_DeviceApp_Init(void)
{
    USB_DeviceConfig_t config;
    USB_Status_t status;

    (void)memset(&config, 0, sizeof(config));
    USB_DeviceApp_BuildUniqueSerial();
    CDC_ACM_ContextInit(&g_usb_cdc);
    (void)memset(g_usb_msc_ram, 0, sizeof(g_usb_msc_ram));
    if (Storage_Ram_InitWritable(&g_usb_msc_storage,
            &g_usb_msc_ram_context, g_usb_msc_ram,
            sizeof(g_usb_msc_ram)) != STORAGE_STATUS_OK)
        return USB_STATUS_ERROR;
    if (MscScsi_Init(&g_usb_msc_scsi, &g_usb_msc_storage, 1U) !=
        STORAGE_STATUS_OK)
        return USB_STATUS_ERROR;
    MscBot_ContextInit(&g_usb_msc_bot, &g_usb_msc_scsi);
    HID_Generic_ContextInit(&g_usb_hid);

    config.hal = USB_F401_OTG_FS_GetDriver();
    config.hal_context = &g_usb_device;
    if (USB_Composite_Init(&g_usb_composite,
            CDC_ACM_GetClassDriver(), &g_usb_cdc,
            MscBot_GetClassDriver(), &g_usb_msc_bot,
            HID_Generic_GetClassDriver(), &g_usb_hid) != USB_STATUS_OK)
        return USB_STATUS_ERROR;
    config.class_driver = USB_Composite_GetClassDriver();
    config.class_context = &g_usb_composite;
    config.get_descriptor = CDC_Descriptors_Get;
    config.configuration_count = 1U;
    config.descriptor_context = (void *)&g_usb_identity;
    config.setup_request = USB_DeviceApp_SetupRequest;
    config.setup_context = NULL;
    config.control_in_prepare = USB_DeviceApp_ControlInPrepare;
    config.control_in_context = NULL;
    config.control_out_prepare = USB_DeviceApp_ControlOutPrepare;
    config.control_out_complete = USB_DeviceApp_ControlOutComplete;
    config.control_out_context = NULL;
    config.set_configuration = USB_DeviceApp_SetConfiguration;
    config.configuration_context = NULL;

    status = USB_Core_Init(&g_usb_device, &config);
    if (status != USB_STATUS_OK)
        return status;

    CDC_ACM_BindDevice(&g_usb_cdc, &g_usb_device);
    if (MscBot_BindDevice(&g_usb_msc_bot, &g_usb_device) != USB_STATUS_OK)
        return USB_STATUS_ERROR;
    if (HID_Generic_BindDevice(&g_usb_hid, &g_usb_device) != USB_STATUS_OK)
        return USB_STATUS_ERROR;

    USB_CommandApp_Init(&g_usb_command_app,
        FW_VERSION_MAJOR, FW_VERSION_MINOR, FW_VERSION_BUILD,
        NULL, NULL);
    USB_CommandCdc_Init(&g_usb_command_bridge, &g_usb_cdc,
        USB_CommandApp_Dispatch, &g_usb_command_app);

    status = USB_Core_Start(&g_usb_device);
    if (status != USB_STATUS_OK)
    {
        (void)USB_Core_Stop(&g_usb_device);
        return status;
    }

    return USB_STATUS_OK;
}

void USB_DeviceApp_Poll(void)
{
    USB_CommandCdc_Poll(&g_usb_command_bridge);
    HID_Generic_Poll(&g_usb_hid);
    MscBot_Poll(&g_usb_msc_bot);
    USB_F401_OTG_FS_DebugPoll();
}

USB_Status_t USB_DeviceApp_Transmit(const uint8_t *data, uint16_t length)
{
    return CDC_ACM_Transmit(&g_usb_cdc, data, length);
}

USB_Status_t USB_DeviceApp_HIDReadReport(uint8_t *report,
    uint16_t capacity, uint16_t *length)
{
    return HID_Generic_ReadReport(&g_usb_hid, report, capacity, length);
}

USB_Status_t USB_DeviceApp_HIDSendReport(const uint8_t *report,
    uint16_t length)
{
    return HID_Generic_SendReport(&g_usb_hid, report, length);
}
