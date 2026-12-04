#ifndef BL_FLASH_F401_GEOMETRY_H
#define BL_FLASH_F401_GEOMETRY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "../config/bl_flash_config.h"

#define BL_F401_SECTOR_INVALID 0xFFFFFFFFUL

static inline uint32_t BL_F401_FlashSectorForAddress(uint32_t address)
{
    if (address < BL_FLASH_START_ADDRESS || address > BL_FLASH_END_ADDRESS)
        return BL_F401_SECTOR_INVALID;
    if (address < 0x08004000UL) return 0U;
    if (address < 0x08008000UL) return 1U;
    if (address < 0x0800C000UL) return 2U;
    if (address < 0x08010000UL) return 3U;
    if (address < 0x08020000UL) return 4U;
    return 5U;
}

static inline uint32_t BL_F401_FlashSectorStart(uint32_t sector)
{
    static const uint32_t starts[6] = {
        0x08000000UL, 0x08004000UL, 0x08008000UL,
        0x0800C000UL, 0x08010000UL, 0x08020000UL
    };
    return (sector < 6U) ? starts[sector] : BL_F401_SECTOR_INVALID;
}

static inline uint32_t BL_F401_FlashSectorEndExclusive(uint32_t sector)
{
    static const uint32_t ends[6] = {
        0x08004000UL, 0x08008000UL, 0x0800C000UL,
        0x08010000UL, 0x08020000UL, 0x08040000UL
    };
    return (sector < 6U) ? ends[sector] : BL_F401_SECTOR_INVALID;
}

static inline bool BL_F401_FlashGetEraseSectorRange(
    uint32_t address,
    uint32_t length,
    bool metadata,
    uint32_t *first_sector,
    uint32_t *last_sector)
{
    uint32_t end_exclusive;
    uint32_t first;
    uint32_t last;

    if (first_sector == NULL || last_sector == NULL || length == 0U)
        return false;

    end_exclusive = address + length;
    if (end_exclusive < address)
        return false;

    if (metadata)
    {
        if (address < BL_METADATA_START_ADDRESS ||
            end_exclusive > (BL_METADATA_START_ADDRESS + BL_METADATA_SIZE))
            return false;
    }
    else
    {
        if (address < BL_APP_START_ADDRESS ||
            end_exclusive > (BL_APP_START_ADDRESS + BL_APP_SIZE))
            return false;
    }

    first = BL_F401_FlashSectorForAddress(address);
    last = BL_F401_FlashSectorForAddress(end_exclusive - 1U);

    if (first == BL_F401_SECTOR_INVALID ||
        last == BL_F401_SECTOR_INVALID)
        return false;

    if (metadata)
    {
        if (first != 5U || last != 5U) return false;
    }
    else
    {
        if (first < 1U || last > 4U) return false;
    }

    /* Erase requests must cover complete sectors, never partial ranges. */
    if ((address != BL_F401_FlashSectorStart(first)) ||
        (end_exclusive != BL_F401_FlashSectorEndExclusive(last)))
        return false;

    *first_sector = first;
    *last_sector = last;
    return true;
}

#endif /* BL_FLASH_F401_GEOMETRY_H */
