#ifndef MSC_SCSI_H
#define MSC_SCSI_H

#include <stdint.h>
#include "../../../storage/storage.h"

#define MSC_SCSI_BLOCK_SIZE       512U
#define MSC_SCSI_INQUIRY_SIZE     36U
#define MSC_SCSI_SENSE_SIZE      18U

typedef enum
{
    MSC_SCSI_STATUS_GOOD = 0U,
    MSC_SCSI_STATUS_CHECK_CONDITION = 1U
} MscScsi_Status_t;

typedef struct
{
    uint8_t sense_key;
    uint8_t asc;
    uint8_t ascq;
} MscScsi_Sense_t;

typedef struct
{
    Storage_t *storage;
    MscScsi_Sense_t sense;
    uint8_t removable;
} MscScsi_t;

typedef struct
{
    MscScsi_Status_t status;
    uint32_t data_in_length;
} MscScsi_Result_t;

/** Initialize the SCSI command processor over a byte-addressable LUN. */
Storage_Status_t MscScsi_Init(
    MscScsi_t *scsi, Storage_t *storage, uint8_t removable);

/**
 * Execute one SCSI command.
 *
 * For data-in commands, data_in/data_in_capacity receive the response.
 * For WRITE(10), data_out/data_out_length must contain the complete payload.
 * This synchronous core performs no USB endpoint operations.
 */
MscScsi_Result_t MscScsi_Execute(
    MscScsi_t *scsi,
    const uint8_t *cdb,
    uint8_t cdb_length,
    const uint8_t *data_out,
    uint32_t data_out_length,
    uint8_t *data_in,
    uint32_t data_in_capacity);

#endif /* MSC_SCSI_H */
