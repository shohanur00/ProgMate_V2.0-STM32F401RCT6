#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "msc_scsi.h"

#define SCSI_OP_TEST_UNIT_READY  0x00U
#define SCSI_OP_REQUEST_SENSE   0x03U
#define SCSI_OP_INQUIRY         0x12U
#define SCSI_OP_MODE_SENSE6     0x1AU
#define SCSI_OP_START_STOP      0x1BU
#define SCSI_OP_READ_CAPACITY10 0x25U
#define SCSI_OP_READ10          0x28U
#define SCSI_OP_WRITE10         0x2AU
#define SCSI_OP_MODE_SENSE10    0x5AU

#define SENSE_NO_SENSE          0x00U
#define SENSE_NOT_READY         0x02U
#define SENSE_ILLEGAL_REQUEST   0x05U
#define SENSE_DATA_PROTECT      0x07U
#define ASC_INVALID_COMMAND     0x20U
#define ASC_INVALID_FIELD       0x24U
#define ASC_LBA_OUT_OF_RANGE    0x21U
#define ASC_WRITE_PROTECTED     0x27U
#define ASC_MEDIUM_NOT_PRESENT  0x3AU

static uint16_t MscScsi_ReadBe16(const uint8_t *p)
{
    return (uint16_t)(((uint16_t)p[0] << 8) | p[1]);
}

static uint32_t MscScsi_ReadBe32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

static void MscScsi_WriteBe32(uint8_t *p, uint32_t value)
{
    p[0] = (uint8_t)(value >> 24);
    p[1] = (uint8_t)(value >> 16);
    p[2] = (uint8_t)(value >> 8);
    p[3] = (uint8_t)value;
}

static MscScsi_Result_t MscScsi_Fail(
    MscScsi_t *scsi, uint8_t key, uint8_t asc, uint8_t ascq)
{
    MscScsi_Result_t result = {MSC_SCSI_STATUS_CHECK_CONDITION, 0U};
    scsi->sense.sense_key = key;
    scsi->sense.asc = asc;
    scsi->sense.ascq = ascq;
    return result;
}

static MscScsi_Result_t MscScsi_Good(uint32_t length)
{
    MscScsi_Result_t result = {MSC_SCSI_STATUS_GOOD, length};
    return result;
}

static uint32_t MscScsi_BlockCount(const MscScsi_t *scsi)
{
    return (scsi->storage->capacity_bytes / MSC_SCSI_BLOCK_SIZE);
}

Storage_Status_t MscScsi_Init(
    MscScsi_t *scsi, Storage_t *storage, uint8_t removable)
{
    if ((scsi == NULL) || (storage == NULL) ||
        (storage->context == NULL) || (storage->read == NULL) ||
        ((storage->capacity_bytes % MSC_SCSI_BLOCK_SIZE) != 0U))
        return STORAGE_STATUS_INVALID_ARGUMENT;

    scsi->storage = storage;
    scsi->sense.sense_key = SENSE_NO_SENSE;
    scsi->sense.asc = 0U;
    scsi->sense.ascq = 0U;
    scsi->removable = (removable != 0U) ? 1U : 0U;
    return STORAGE_STATUS_OK;
}

MscScsi_Result_t MscScsi_Execute(
    MscScsi_t *scsi,
    const uint8_t *cdb,
    uint8_t cdb_length,
    const uint8_t *data_out,
    uint32_t data_out_length,
    uint8_t *data_in,
    uint32_t data_in_capacity)
{
    uint32_t lba;
    uint32_t blocks;
    uint32_t bytes;
    uint32_t offset;
    uint8_t allocation;

    if ((scsi == NULL) || (scsi->storage == NULL) ||
        (cdb == NULL) || (cdb_length == 0U))
        return (MscScsi_Result_t){MSC_SCSI_STATUS_CHECK_CONDITION, 0U};

    switch (cdb[0])
    {
        case SCSI_OP_TEST_UNIT_READY:
            if (cdb_length < 6U)
                return MscScsi_Fail(scsi, SENSE_ILLEGAL_REQUEST,
                                    ASC_INVALID_FIELD, 0U);
            return MscScsi_Good(0U);

        case SCSI_OP_INQUIRY:
            if ((cdb_length < 6U) || ((cdb[1] & 0x03U) != 0U) ||
                (data_in == NULL))
                return MscScsi_Fail(scsi, SENSE_ILLEGAL_REQUEST,
                                    ASC_INVALID_FIELD, 0U);
            allocation = cdb[4];
            if (data_in_capacity < 36U)
                return MscScsi_Fail(scsi, SENSE_ILLEGAL_REQUEST,
                                    ASC_INVALID_FIELD, 0U);
            (void)memset(data_in, 0, 36U);
            data_in[0] = 0x00U;
            data_in[1] = scsi->removable ? 0x80U : 0x00U;
            data_in[2] = 0x05U;
            data_in[3] = 0x02U;
            data_in[4] = 31U;
            (void)memcpy(&data_in[8], "PROGMATE", 8U);
            (void)memcpy(&data_in[16], "RAM DISK        ", 16U);
            (void)memcpy(&data_in[32], "1.0 ", 4U);
            return MscScsi_Good((allocation < 36U) ? allocation : 36U);

        case SCSI_OP_REQUEST_SENSE:
            if ((cdb_length < 6U) || (data_in == NULL) ||
                (data_in_capacity < MSC_SCSI_SENSE_SIZE))
                return MscScsi_Fail(scsi, SENSE_ILLEGAL_REQUEST,
                                    ASC_INVALID_FIELD, 0U);
            allocation = cdb[4];
            (void)memset(data_in, 0, MSC_SCSI_SENSE_SIZE);
            data_in[0] = 0x70U;
            data_in[2] = scsi->sense.sense_key;
            data_in[7] = 10U;
            data_in[12] = scsi->sense.asc;
            data_in[13] = scsi->sense.ascq;
            scsi->sense.sense_key = SENSE_NO_SENSE;
            scsi->sense.asc = 0U;
            scsi->sense.ascq = 0U;
            return MscScsi_Good((allocation < MSC_SCSI_SENSE_SIZE) ?
                                allocation : MSC_SCSI_SENSE_SIZE);

        case SCSI_OP_READ_CAPACITY10:
            if ((cdb_length < 10U) || (data_in == NULL) ||
                (data_in_capacity < 8U))
                return MscScsi_Fail(scsi, SENSE_ILLEGAL_REQUEST,
                                    ASC_INVALID_FIELD, 0U);
            if (MscScsi_BlockCount(scsi) == 0U)
                return MscScsi_Fail(scsi, SENSE_NOT_READY,
                                    ASC_MEDIUM_NOT_PRESENT, 0U);
            MscScsi_WriteBe32(&data_in[0],
                              MscScsi_BlockCount(scsi) - 1U);
            MscScsi_WriteBe32(&data_in[4], MSC_SCSI_BLOCK_SIZE);
            return MscScsi_Good(8U);

        case SCSI_OP_MODE_SENSE6:
        case SCSI_OP_MODE_SENSE10:
        {
            uint8_t is10 = (cdb[0] == SCSI_OP_MODE_SENSE10) ? 1U : 0U;
            uint32_t response_length = is10 ? 8U : 4U;
            if ((cdb_length < (is10 ? 10U : 6U)) ||
                (data_in == NULL) || (data_in_capacity < response_length))
                return MscScsi_Fail(scsi, SENSE_ILLEGAL_REQUEST,
                                    ASC_INVALID_FIELD, 0U);
            (void)memset(data_in, 0, response_length);
            if (scsi->storage->write == NULL)
                data_in[is10 ? 3U : 2U] = 0x80U;
            return MscScsi_Good(response_length);
        }

        case SCSI_OP_START_STOP:
            if (cdb_length < 6U)
                return MscScsi_Fail(scsi, SENSE_ILLEGAL_REQUEST,
                                    ASC_INVALID_FIELD, 0U);
            return MscScsi_Good(0U);

        case SCSI_OP_READ10:
        case SCSI_OP_WRITE10:
            if (cdb_length < 10U)
                return MscScsi_Fail(scsi, SENSE_ILLEGAL_REQUEST,
                                    ASC_INVALID_FIELD, 0U);
            lba = MscScsi_ReadBe32(&cdb[2]);
            blocks = MscScsi_ReadBe16(&cdb[7]);
            if (blocks == 0U)
                return MscScsi_Good(0U);
            if ((lba >= MscScsi_BlockCount(scsi)) ||
                (blocks > (MscScsi_BlockCount(scsi) - lba)))
                return MscScsi_Fail(scsi, SENSE_ILLEGAL_REQUEST,
                                    ASC_LBA_OUT_OF_RANGE, 0U);
            bytes = blocks * MSC_SCSI_BLOCK_SIZE;
            offset = lba * MSC_SCSI_BLOCK_SIZE;

            if (cdb[0] == SCSI_OP_READ10)
            {
                if ((data_in == NULL) || (data_in_capacity < bytes))
                    return MscScsi_Fail(scsi, SENSE_ILLEGAL_REQUEST,
                                        ASC_INVALID_FIELD, 0U);
                if (Storage_ReadExact(scsi->storage, offset,
                                      data_in, bytes) != STORAGE_STATUS_OK)
                    return MscScsi_Fail(scsi, SENSE_NOT_READY,
                                        ASC_MEDIUM_NOT_PRESENT, 0U);
                return MscScsi_Good(bytes);
            }

            if (scsi->storage->write == NULL)
                return MscScsi_Fail(scsi, SENSE_DATA_PROTECT,
                                    ASC_WRITE_PROTECTED, 0U);
            if ((data_out == NULL) || (data_out_length != bytes))
                return MscScsi_Fail(scsi, SENSE_ILLEGAL_REQUEST,
                                    ASC_INVALID_FIELD, 0U);
            if (Storage_WriteExact(scsi->storage, offset,
                                   data_out, bytes) != STORAGE_STATUS_OK)
                return MscScsi_Fail(scsi, SENSE_NOT_READY,
                                    ASC_MEDIUM_NOT_PRESENT, 0U);
            if (Storage_Flush(scsi->storage) != STORAGE_STATUS_OK)
                return MscScsi_Fail(scsi, SENSE_NOT_READY,
                                    ASC_MEDIUM_NOT_PRESENT, 0U);
            return MscScsi_Good(bytes);

        default:
            return MscScsi_Fail(scsi, SENSE_ILLEGAL_REQUEST,
                                ASC_INVALID_COMMAND, 0U);
    }
}
