#include "bl_metadata.h"

#include "../flash/bl_flash.h"
#include "../config/bl_flash_config.h"
#include "cdefs/cdefs.h"

bool BL_Metadata_Save(const BL_FirmwareMetadata_t *metadata)
{
    if ((metadata == NULL) ||
        (metadata->magic != BL_FIRMWARE_METADATA_MAGIC) ||
        !BL_Metadata_IsValid(metadata))
    {
        return false;
    }

    if (!BL_Flash_Erase_MetaData(BL_METADATA_START_ADDRESS, BL_METADATA_SIZE))
        return false;

    if (!BL_Flash_Write_MetaData(BL_METADATA_START_ADDRESS,
                                 (const uint8_t *)metadata,
                                 sizeof(BL_FirmwareMetadata_t)))
        return false;

    return BL_Flash_Verify_MetaData(BL_METADATA_START_ADDRESS,
                                    (const uint8_t *)metadata,
                                    sizeof(BL_FirmwareMetadata_t));
}

bool BL_Metadata_Read(BL_FirmwareMetadata_t *metadata)
{
    if (metadata == NULL) return false;
    return BL_Flash_Read_MetaData(BL_METADATA_START_ADDRESS,
                                  (uint8_t *)metadata,
                                  sizeof(BL_FirmwareMetadata_t));
}

bool BL_Metadata_IsValid(const BL_FirmwareMetadata_t *metadata)
{
    uint64_t app_start;
    uint64_t app_end;
    uint64_t image_end;

    if ((metadata == NULL) ||
        (metadata->magic != BL_FIRMWARE_METADATA_MAGIC) ||
        (metadata->size == 0U) ||
        (metadata->update_status != BL_UPDATE_STATUS_VALID))
        return false;

    app_start = (uint64_t)BL_APP_START_ADDRESS;
    app_end = app_start + (uint64_t)BL_APP_SIZE;
    image_end = (uint64_t)metadata->start_address + (uint64_t)metadata->size;

    return ((uint64_t)metadata->start_address >= app_start) &&
           ((uint64_t)metadata->start_address < app_end) &&
           (image_end > (uint64_t)metadata->start_address) &&
           (image_end <= app_end);
}
