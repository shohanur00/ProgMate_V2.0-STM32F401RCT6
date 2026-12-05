#ifndef MSC_BOT_H
#define MSC_BOT_H

#include <stdint.h>
#include "../usb_class.h"
#include "../../core/usb_device.h"
#include "msc_scsi.h"

#ifdef __cplusplus
extern "C" {
#endif

#define MSC_BOT_INTERFACE       3U
#define MSC_BOT_EP_OUT          0x03U
#define MSC_BOT_EP_IN           0x83U
#define MSC_BOT_FS_PACKET_SIZE  64U
#define MSC_BOT_CBW_SIZE        31U
#define MSC_BOT_CSW_SIZE        13U

typedef enum
{
    MSC_BOT_STATE_DISABLED = 0U,
    MSC_BOT_STATE_WAIT_CBW,
    MSC_BOT_STATE_CBW_READY,
    MSC_BOT_STATE_DATA_IN_READY,
    MSC_BOT_STATE_DATA_IN_BUSY,
    MSC_BOT_STATE_DATA_OUT_READY,
    MSC_BOT_STATE_DATA_OUT_BUSY,
    MSC_BOT_STATE_CSW_READY,
    MSC_BOT_STATE_CSW_BUSY,
    MSC_BOT_STATE_RECOVERY
} MscBot_State_t;

typedef struct
{
    USB_Device_t *device;
    MscScsi_t *scsi;
    volatile MscBot_State_t state;
    volatile uint8_t configured;
    uint8_t in_open;
    uint8_t out_open;
    volatile uint8_t event_pending;
    volatile uint8_t event_endpoint;
    volatile uint16_t event_length;
    uint8_t cbw[MSC_BOT_CBW_SIZE];
    uint8_t csw[MSC_BOT_CSW_SIZE];
    uint8_t sector[MSC_SCSI_BLOCK_SIZE];
    uint8_t cdb[16];
    uint8_t cdb_length;
    uint8_t command;
    uint8_t csw_status;
    uint32_t tag;
    uint32_t transfer_length;
    uint32_t residue;
    uint32_t transferred;
    uint32_t lba;
    uint32_t blocks_remaining;
    uint16_t chunk_length;
    uint8_t direction_in;
    uint8_t reset_seen;
    uint8_t clear_in_seen;
    uint8_t clear_out_seen;
} MscBot_t;

void MscBot_ContextInit(MscBot_t *bot, MscScsi_t *scsi);
const USB_ClassDriver_t *MscBot_GetClassDriver(void);
USB_Status_t MscBot_BindDevice(MscBot_t *bot, USB_Device_t *device);
USB_Status_t MscBot_SetConfiguration(void *context, uint8_t configuration);
USB_Status_t MscBot_SetupRequest(void *context, const USB_SetupPacket_t *setup);
USB_Status_t MscBot_ControlInPrepare(void *context,
    const USB_SetupPacket_t *setup, const uint8_t **buffer, uint16_t *length);
void MscBot_Poll(MscBot_t *bot);

#ifdef __cplusplus
}
#endif
#endif
