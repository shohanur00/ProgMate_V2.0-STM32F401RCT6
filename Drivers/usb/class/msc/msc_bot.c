#include "msc_bot.h"

#include <stddef.h>
#include <string.h>

#define MSC_BOT_CBW_SIGNATURE 0x43425355UL
#define MSC_BOT_CSW_SIGNATURE 0x53425355UL
#define MSC_BOT_CSW_PASSED    0U
#define MSC_BOT_CSW_FAILED    1U
#define SCSI_READ10           0x28U
#define SCSI_WRITE10          0x2AU

static uint32_t MscBot_ReadLe32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8U) |
           ((uint32_t)p[2] << 16U) | ((uint32_t)p[3] << 24U);
}

static void MscBot_WriteLe32(uint8_t *p, uint32_t value)
{
    p[0] = (uint8_t)value;
    p[1] = (uint8_t)(value >> 8U);
    p[2] = (uint8_t)(value >> 16U);
    p[3] = (uint8_t)(value >> 24U);
}

static uint32_t MscBot_ReadBe32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24U) | ((uint32_t)p[1] << 16U) |
           ((uint32_t)p[2] << 8U) | (uint32_t)p[3];
}

static void MscBot_WriteBe32(uint8_t *p, uint32_t value)
{
    p[0] = (uint8_t)(value >> 24U);
    p[1] = (uint8_t)(value >> 16U);
    p[2] = (uint8_t)(value >> 8U);
    p[3] = (uint8_t)value;
}

static USB_Status_t MscBot_ArmCbw(MscBot_t *bot)
{
    if ((bot == NULL) || (bot->device == NULL) ||
        (bot->configured == 0U) || (bot->out_open == 0U))
        return USB_STATUS_NOT_INITIALIZED;

    bot->state = MSC_BOT_STATE_WAIT_CBW;
    {
        USB_Status_t status = USB_Endpoint_Transfer(bot->device,
            MSC_BOT_EP_OUT, bot->cbw, MSC_BOT_CBW_SIZE);
        if (status != USB_STATUS_OK)
            bot->state = MSC_BOT_STATE_RECOVERY;
        return status;
    }
}

static USB_Status_t MscBot_SubmitCsw(MscBot_t *bot)
{
    MscBot_WriteLe32(&bot->csw[0], MSC_BOT_CSW_SIGNATURE);
    MscBot_WriteLe32(&bot->csw[4], bot->tag);
    MscBot_WriteLe32(&bot->csw[8], bot->residue);
    bot->csw[12] = bot->csw_status;
    bot->state = MSC_BOT_STATE_CSW_BUSY;
    {
        USB_Status_t status = USB_Endpoint_Transfer(bot->device,
            MSC_BOT_EP_IN, bot->csw, MSC_BOT_CSW_SIZE);
        if (status != USB_STATUS_OK)
            bot->state = MSC_BOT_STATE_RECOVERY;
        return status;
    }
}

static void MscBot_FailCommand(MscBot_t *bot)
{
    bot->csw_status = MSC_BOT_CSW_FAILED;
    bot->state = MSC_BOT_STATE_CSW_READY;
}

static USB_Status_t MscBot_SubmitDataIn(MscBot_t *bot)
{
    USB_Status_t status;
    bot->state = MSC_BOT_STATE_DATA_IN_BUSY;
    status = USB_Endpoint_Transfer(bot->device, MSC_BOT_EP_IN,
                                   bot->sector, bot->chunk_length);
    if (status != USB_STATUS_OK)
        bot->state = MSC_BOT_STATE_RECOVERY;
    return status;
}

static USB_Status_t MscBot_QueueNextReadSector(MscBot_t *bot)
{
    uint8_t cdb[16] = {0};
    MscScsi_Result_t result;

    cdb[0] = SCSI_READ10;
    MscBot_WriteBe32(&cdb[2], bot->lba);
    cdb[7] = 0U;
    cdb[8] = 1U;
    result = MscScsi_Execute(bot->scsi, cdb, 10U, NULL, 0U,
                             bot->sector, sizeof(bot->sector));
    if ((result.status != MSC_SCSI_STATUS_GOOD) ||
        (result.data_in_length != MSC_SCSI_BLOCK_SIZE))
    {
        MscBot_FailCommand(bot);
        return USB_STATUS_OK;
    }

    bot->chunk_length = MSC_SCSI_BLOCK_SIZE;
    bot->state = MSC_BOT_STATE_DATA_IN_READY;
    return USB_STATUS_OK;
}

static USB_Status_t MscBot_ProcessCbw(MscBot_t *bot)
{
    uint32_t expected;
    uint8_t flags;
    MscScsi_Result_t result;

    if (MscBot_ReadLe32(&bot->cbw[0]) != MSC_BOT_CBW_SIGNATURE ||
        bot->cbw[13] != 0U ||
        (bot->cbw[14] == 0U) || (bot->cbw[14] > 16U))
    {
        bot->state = MSC_BOT_STATE_RECOVERY;
        (void)USB_Endpoint_Stall(bot->device, MSC_BOT_EP_OUT);
        (void)USB_Endpoint_Stall(bot->device, MSC_BOT_EP_IN);
        return USB_STATUS_ERROR;
    }

    bot->tag = MscBot_ReadLe32(&bot->cbw[4]);
    bot->transfer_length = MscBot_ReadLe32(&bot->cbw[8]);
    bot->residue = bot->transfer_length;
    bot->transferred = 0U;
    bot->csw_status = MSC_BOT_CSW_PASSED;
    flags = bot->cbw[12];
    bot->direction_in = (uint8_t)((flags & 0x80U) != 0U);
    bot->cdb_length = (uint8_t)(bot->cbw[14] & 0x1FU);
    (void)memcpy(bot->cdb, &bot->cbw[15], bot->cdb_length);
    bot->command = bot->cdb[0];

    if ((flags & 0x7FU) != 0U)
    {
        MscBot_FailCommand(bot);
        return USB_STATUS_OK;
    }

    if ((bot->command == SCSI_READ10) ||
        (bot->command == SCSI_WRITE10))
    {
        uint32_t blocks;
        if (bot->cdb_length < 10U)
        {
            MscBot_FailCommand(bot);
            return USB_STATUS_OK;
        }

        bot->lba = MscBot_ReadBe32(&bot->cdb[2]);
        blocks = ((uint32_t)bot->cdb[7] << 8U) | bot->cdb[8];
        expected = blocks * MSC_SCSI_BLOCK_SIZE;
        if ((expected != bot->transfer_length) ||
            ((bot->command == SCSI_READ10) && (bot->direction_in == 0U)) ||
            ((bot->command == SCSI_WRITE10) && (bot->direction_in != 0U)))
        {
            MscBot_FailCommand(bot);
            return USB_STATUS_OK;
        }

        bot->blocks_remaining = blocks;
        if (blocks == 0U)
        {
            bot->state = MSC_BOT_STATE_CSW_READY;
            return USB_STATUS_OK;
        }
        if (bot->command == SCSI_READ10)
        {
            bot->state = MSC_BOT_STATE_DATA_IN_READY;
            return USB_STATUS_OK;
        }

        bot->state = MSC_BOT_STATE_DATA_OUT_READY;
        return USB_STATUS_OK;
    }

    if (bot->transfer_length == 0U)
    {
        result = MscScsi_Execute(bot->scsi, bot->cdb, bot->cdb_length,
                                 NULL, 0U, NULL, 0U);
        if (result.status != MSC_SCSI_STATUS_GOOD)
            bot->csw_status = MSC_BOT_CSW_FAILED;
        bot->state = MSC_BOT_STATE_CSW_READY;
        return USB_STATUS_OK;
    }

    if (bot->direction_in == 0U)
    {
        /* The initial BOT implementation deliberately rejects non-block OUT
         * payloads; it never accepts an unbounded host-provided data stage. */
        MscBot_FailCommand(bot);
        return USB_STATUS_OK;
    }

    result = MscScsi_Execute(bot->scsi, bot->cdb, bot->cdb_length,
                             NULL, 0U, bot->sector, sizeof(bot->sector));
    if (result.status != MSC_SCSI_STATUS_GOOD)
    {
        MscBot_FailCommand(bot);
        return USB_STATUS_OK;
    }

    bot->chunk_length = (uint16_t)result.data_in_length;
    if (bot->chunk_length > bot->transfer_length)
        bot->chunk_length = (uint16_t)bot->transfer_length;
    bot->residue -= bot->chunk_length;
    return MscBot_SubmitDataIn(bot);
}

static USB_Status_t MscBot_ProcessWriteSector(MscBot_t *bot)
{
    uint8_t cdb[16] = {0};
    MscScsi_Result_t result;

    cdb[0] = SCSI_WRITE10;
    MscBot_WriteBe32(&cdb[2], bot->lba);
    cdb[8] = 1U;
    result = MscScsi_Execute(bot->scsi, cdb, 10U,
                             bot->sector, MSC_SCSI_BLOCK_SIZE,
                             NULL, 0U);
    if (result.status != MSC_SCSI_STATUS_GOOD)
    {
        MscBot_FailCommand(bot);
        return USB_STATUS_OK;
    }

    bot->transferred += MSC_SCSI_BLOCK_SIZE;
    bot->residue -= MSC_SCSI_BLOCK_SIZE;
    bot->lba++;
    bot->blocks_remaining--;
    bot->state = (bot->blocks_remaining == 0U)
        ? MSC_BOT_STATE_CSW_READY : MSC_BOT_STATE_DATA_OUT_READY;
    return USB_STATUS_OK;
}

static USB_Status_t MscBot_Init(void *context)
{
    MscBot_t *bot = (MscBot_t *)context;
    if ((bot == NULL) || (bot->scsi == NULL))
        return USB_STATUS_INVALID_PARAM;
    bot->configured = 0U;
    bot->in_open = 0U;
    bot->out_open = 0U;
    bot->event_pending = 0U;
    bot->reset_seen = 0U;
    bot->clear_in_seen = 0U;
    bot->clear_out_seen = 0U;
    bot->state = MSC_BOT_STATE_DISABLED;
    return USB_STATUS_OK;
}

static void MscBot_Deinit(void *context)
{
    MscBot_t *bot = (MscBot_t *)context;
    if (bot == NULL) return;
    bot->configured = 0U;
    bot->in_open = 0U;
    bot->out_open = 0U;
    bot->event_pending = 0U;
    bot->reset_seen = 0U;
    bot->clear_in_seen = 0U;
    bot->clear_out_seen = 0U;
    bot->state = MSC_BOT_STATE_DISABLED;
}

static USB_Status_t MscBot_OnEvent(void *context, const USB_Event_t *event)
{
    MscBot_t *bot = (MscBot_t *)context;
    if ((bot == NULL) || (event == NULL))
        return USB_STATUS_INVALID_PARAM;

    if (event->type == USB_EVENT_BUS_RESET)
    {
        bot->configured = 0U;
        bot->in_open = 0U;
        bot->out_open = 0U;
        bot->event_pending = 0U;
        bot->reset_seen = 0U;
        bot->clear_in_seen = 0U;
        bot->clear_out_seen = 0U;
        bot->state = MSC_BOT_STATE_DISABLED;
        return USB_STATUS_OK;
    }

    if ((event->type == USB_EVENT_SETUP) &&
        (event->setup.bmRequestType == 0x02U) &&
        (event->setup.bRequest == 0x01U) &&
        (event->setup.wValue == 0U) &&
        (event->setup.wLength == 0U))
    {
        if (event->setup.wIndex == MSC_BOT_EP_IN)
            bot->clear_in_seen = 1U;
        else if (event->setup.wIndex == MSC_BOT_EP_OUT)
            bot->clear_out_seen = 1U;
        return USB_STATUS_OK;
    }

    if ((event->type == USB_EVENT_DATA_OUT) &&
        (event->endpoint_address == MSC_BOT_EP_OUT))
    {
        bot->event_endpoint = MSC_BOT_EP_OUT;
        bot->event_length = event->data_length;
        bot->event_pending = 1U;
        return USB_STATUS_OK;
    }

    if ((event->type == USB_EVENT_DATA_IN) &&
        (event->endpoint_address == MSC_BOT_EP_IN))
    {
        bot->event_endpoint = MSC_BOT_EP_IN;
        bot->event_length = event->data_length;
        bot->event_pending = 1U;
        return USB_STATUS_OK;
    }
    return USB_STATUS_OK;
}

static const USB_ClassDriver_t g_msc_bot_driver =
{
    MscBot_Init, MscBot_Deinit, MscBot_OnEvent
};

void MscBot_ContextInit(MscBot_t *bot, MscScsi_t *scsi)
{
    if (bot == NULL) return;
    (void)memset(bot, 0, sizeof(*bot));
    bot->scsi = scsi;
    bot->state = MSC_BOT_STATE_DISABLED;
}

const USB_ClassDriver_t *MscBot_GetClassDriver(void)
{
    return &g_msc_bot_driver;
}

USB_Status_t MscBot_BindDevice(MscBot_t *bot, USB_Device_t *device)
{
    if ((bot == NULL) || (device == NULL))
        return USB_STATUS_INVALID_PARAM;
    bot->device = device;
    return USB_STATUS_OK;
}

USB_Status_t MscBot_SetConfiguration(void *context, uint8_t configuration)
{
    MscBot_t *bot = (MscBot_t *)context;
    USB_Status_t status;

    if ((bot == NULL) || (bot->device == NULL))
        return USB_STATUS_INVALID_PARAM;
    if (configuration == 0U)
    {
        if (bot->in_open != 0U)
        {
            status = USB_Endpoint_Close(bot->device, MSC_BOT_EP_IN);
            if (status != USB_STATUS_OK) return status;
            bot->in_open = 0U;
        }
        if (bot->out_open != 0U)
        {
            status = USB_Endpoint_Close(bot->device, MSC_BOT_EP_OUT);
            if (status != USB_STATUS_OK) return status;
            bot->out_open = 0U;
        }
        bot->configured = 0U;
        bot->event_pending = 0U;
        bot->reset_seen = 0U;
        bot->clear_in_seen = 0U;
        bot->clear_out_seen = 0U;
        bot->state = MSC_BOT_STATE_DISABLED;
        return USB_STATUS_OK;
    }

    if (configuration != 1U) return USB_STATUS_UNSUPPORTED;
    if (bot->configured != 0U) return USB_STATUS_OK;

    status = USB_Endpoint_Open(bot->device, MSC_BOT_EP_OUT,
        USB_ENDPOINT_BULK, MSC_BOT_FS_PACKET_SIZE, 0U);
    if (status != USB_STATUS_OK) return status;
    bot->out_open = 1U;

    status = USB_Endpoint_Open(bot->device, MSC_BOT_EP_IN,
        USB_ENDPOINT_BULK, MSC_BOT_FS_PACKET_SIZE, 0U);
    if (status != USB_STATUS_OK)
    {
        (void)USB_Endpoint_Close(bot->device, MSC_BOT_EP_OUT);
        bot->out_open = 0U;
        return status;
    }
    bot->in_open = 1U;
    bot->configured = 1U;
    bot->event_pending = 0U;
    return MscBot_ArmCbw(bot);
}

USB_Status_t MscBot_SetupRequest(void *context, const USB_SetupPacket_t *setup)
{
    MscBot_t *bot = (MscBot_t *)context;
    if ((bot == NULL) || (setup == NULL))
        return USB_STATUS_INVALID_PARAM;
    if ((setup->bmRequestType != 0x21U) ||
        (setup->wIndex != MSC_BOT_INTERFACE) ||
        (setup->wValue != 0U) || (setup->wLength != 0U))
        return USB_STATUS_UNSUPPORTED;

    if (setup->bRequest == 0xFFU) /* Bulk-Only Mass Storage Reset */
    {
        bot->event_pending = 0U;
        bot->state = MSC_BOT_STATE_RECOVERY;
        bot->reset_seen = 1U;
        bot->clear_in_seen = 0U;
        bot->clear_out_seen = 0U;
        bot->residue = 0U;
        bot->transferred = 0U;
        return USB_STATUS_OK;
    }
    return USB_STATUS_UNSUPPORTED;
}

USB_Status_t MscBot_ControlInPrepare(void *context,
    const USB_SetupPacket_t *setup, const uint8_t **buffer, uint16_t *length)
{
    static const uint8_t max_lun = 0U;
    MscBot_t *bot = (MscBot_t *)context;
    if ((bot == NULL) || (setup == NULL) ||
        (buffer == NULL) || (length == NULL))
        return USB_STATUS_INVALID_PARAM;
    if ((setup->bmRequestType != 0xA1U) ||
        (setup->bRequest != 0xFEU) ||
        (setup->wIndex != MSC_BOT_INTERFACE) ||
        (setup->wValue != 0U) || (setup->wLength != 1U))
        return USB_STATUS_UNSUPPORTED;
    *buffer = &max_lun;
    *length = 1U;
    return USB_STATUS_OK;
}

void MscBot_Poll(MscBot_t *bot)
{
    USB_Status_t status;

    if ((bot == NULL) || (bot->configured == 0U) ||
        (bot->device == NULL))
        return;

    if ((bot->state == MSC_BOT_STATE_RECOVERY) &&
        (bot->reset_seen != 0U) &&
        (bot->clear_in_seen != 0U) &&
        (bot->clear_out_seen != 0U))
    {
        bot->reset_seen = 0U;
        bot->clear_in_seen = 0U;
        bot->clear_out_seen = 0U;
        (void)MscBot_ArmCbw(bot);
        return;
    }

    if (bot->event_pending != 0U)
    {
        uint8_t endpoint = bot->event_endpoint;
        uint16_t length = bot->event_length;
        bot->event_pending = 0U;

        if (endpoint == MSC_BOT_EP_OUT)
        {
            if (bot->state == MSC_BOT_STATE_WAIT_CBW)
            {
                if (length != MSC_BOT_CBW_SIZE)
                {
                    bot->state = MSC_BOT_STATE_RECOVERY;
                    (void)USB_Endpoint_Stall(bot->device, MSC_BOT_EP_OUT);
                    (void)USB_Endpoint_Stall(bot->device, MSC_BOT_EP_IN);
                    return;
                }
                bot->state = MSC_BOT_STATE_CBW_READY;
            }
            else if ((bot->state == MSC_BOT_STATE_DATA_OUT_BUSY) &&
                     (length == MSC_SCSI_BLOCK_SIZE))
            {
                bot->state = MSC_BOT_STATE_DATA_OUT_READY;
                (void)MscBot_ProcessWriteSector(bot);
            }
            else
            {
                bot->state = MSC_BOT_STATE_RECOVERY;
                (void)USB_Endpoint_Stall(bot->device, MSC_BOT_EP_OUT);
                (void)USB_Endpoint_Stall(bot->device, MSC_BOT_EP_IN);
                return;
            }
        }
        else if (endpoint == MSC_BOT_EP_IN)
        {
            if (bot->state == MSC_BOT_STATE_DATA_IN_BUSY)
            {
                if (length != bot->chunk_length)
                {
                    bot->state = MSC_BOT_STATE_RECOVERY;
                    (void)USB_Endpoint_Stall(bot->device, MSC_BOT_EP_OUT);
                    (void)USB_Endpoint_Stall(bot->device, MSC_BOT_EP_IN);
                    return;
                }
                bot->transferred += bot->chunk_length;
                if (bot->command == SCSI_READ10)
                {
                    bot->residue -= bot->chunk_length;
                    bot->lba++;
                    bot->blocks_remaining--;
                    bot->state = (bot->blocks_remaining == 0U)
                        ? MSC_BOT_STATE_CSW_READY
                        : MSC_BOT_STATE_DATA_IN_READY;
                }
                else
                    bot->state = MSC_BOT_STATE_CSW_READY;
            }
            else if (bot->state == MSC_BOT_STATE_CSW_BUSY)
            {
                if (length != MSC_BOT_CSW_SIZE)
                {
                    bot->state = MSC_BOT_STATE_RECOVERY;
                    (void)USB_Endpoint_Stall(bot->device, MSC_BOT_EP_OUT);
                    (void)USB_Endpoint_Stall(bot->device, MSC_BOT_EP_IN);
                    return;
                }
                (void)MscBot_ArmCbw(bot);
            }
        }
    }

    if (bot->state == MSC_BOT_STATE_CBW_READY)
    {
        (void)MscBot_ProcessCbw(bot);
    }
    else if (bot->state == MSC_BOT_STATE_DATA_IN_READY)
    {
        if (bot->command == SCSI_READ10)
            (void)MscBot_QueueNextReadSector(bot);
        if (bot->state == MSC_BOT_STATE_DATA_IN_READY)
            (void)MscBot_SubmitDataIn(bot);
    }
    else if (bot->state == MSC_BOT_STATE_DATA_OUT_READY)
    {
        bot->state = MSC_BOT_STATE_DATA_OUT_BUSY;
        status = USB_Endpoint_Transfer(bot->device, MSC_BOT_EP_OUT,
                                       bot->sector, MSC_SCSI_BLOCK_SIZE);
        if (status != USB_STATUS_OK)
            bot->state = MSC_BOT_STATE_RECOVERY;
    }
    else if (bot->state == MSC_BOT_STATE_CSW_READY)
    {
        (void)MscBot_SubmitCsw(bot);
    }
}
