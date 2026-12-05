#include "bl_flash.h"

#include <stddef.h>
#include "stm32_device.h"
#include "bl_flash_f401_geometry.h"

#define BL_F401_FLASH_KEY1          0x45670123UL
#define BL_F401_FLASH_KEY2          0xCDEF89ABUL
#define BL_F401_WORD_SIZE           4U
#define BL_F401_FLASH_TIMEOUT       4000000UL
/* DS9716: 32-bit PSIZE sector erase max is 500 ms (16 KB),
 * 1.1 s (64 KB), and 2.0 s (128 KB). Allow margin for polling.
 */
#define BL_F401_ERASE_TIMEOUT       150000000UL

#define BL_F401_ERROR_FLAGS (FLASH_SR_OPERR | FLASH_SR_WRPERR | \
                             FLASH_SR_PGAERR | FLASH_SR_PGPERR | \
                             FLASH_SR_PGSERR | FLASH_SR_RDERR)
#define BL_F401_STATUS_FLAGS (FLASH_SR_EOP | BL_F401_ERROR_FLAGS)

static bool BL_F401_WaitReadyWithTimeout(uint32_t timeout)
{
    while ((FLASH->SR & FLASH_SR_BSY) != 0U)
    {
        if (timeout-- == 0U) return false;
    }
    return true;
}

static bool BL_F401_WaitReady(void)
{
    return BL_F401_WaitReadyWithTimeout(BL_F401_FLASH_TIMEOUT);
}

static bool BL_F401_WaitEraseReady(void)
{
    return BL_F401_WaitReadyWithTimeout(BL_F401_ERASE_TIMEOUT);
}

static void BL_F401_ClearStatus(void)
{
    FLASH->SR = BL_F401_STATUS_FLAGS;
}

static bool BL_F401_HasError(void)
{
    return ((FLASH->SR & BL_F401_ERROR_FLAGS) != 0U);
}

static void BL_F401_InvalidateCaches(void)
{
    const uint32_t enabled = FLASH->ACR & (FLASH_ACR_DCEN | FLASH_ACR_ICEN);

    /* RM0368: a cache can only be reset while it is disabled. */
    FLASH->ACR &= ~(FLASH_ACR_DCEN | FLASH_ACR_ICEN);
    FLASH->ACR |= FLASH_ACR_DCRST | FLASH_ACR_ICRST;
    FLASH->ACR &= ~(FLASH_ACR_DCRST | FLASH_ACR_ICRST);
    FLASH->ACR |= enabled;

    __DSB();
    __ISB();
}

static void BL_F401_Unlock(void)
{
    if ((FLASH->CR & FLASH_CR_LOCK) != 0U)
    {
        FLASH->KEYR = BL_F401_FLASH_KEY1;
        FLASH->KEYR = BL_F401_FLASH_KEY2;
    }
}

static void BL_F401_Lock(void)
{
    FLASH->CR |= FLASH_CR_LOCK;
}

static bool BL_F401_IsAppRange(uint32_t address, uint32_t length)
{
    uint32_t end;
    if (length == 0U || address < BL_APP_START_ADDRESS) return false;
    end = address + length;
    if (end < address) return false;
    return end <= (BL_APP_START_ADDRESS + BL_APP_SIZE);
}

static bool BL_F401_IsMetadataRange(uint32_t address, uint32_t length)
{
    uint32_t end;
    if (length == 0U || address < BL_METADATA_START_ADDRESS) return false;
    end = address + length;
    if (end < address) return false;
    return end <= (BL_METADATA_START_ADDRESS + BL_METADATA_SIZE);
}

static bool BL_F401_IsRangeValid(uint32_t address, uint32_t length,
                                 bool metadata)
{
    return metadata ? BL_F401_IsMetadataRange(address, length)
                    : BL_F401_IsAppRange(address, length);
}

static bool BL_F401_EraseRange(uint32_t address, uint32_t length,
                               bool metadata)
{
    uint32_t first_sector;
    uint32_t last_sector;
    uint32_t sector;
    bool modified = false;

    if (!BL_F401_IsRangeValid(address, length, metadata) ||
        !BL_F401_FlashGetEraseSectorRange(address, length, metadata,
                                          &first_sector, &last_sector))
    {
        return false;
    }

    if (!BL_F401_WaitEraseReady()) return false;
    BL_F401_Unlock();
    if ((FLASH->CR & FLASH_CR_LOCK) != 0U) return false;

    for (sector = first_sector; sector <= last_sector; ++sector)
    {
        if (!BL_F401_WaitEraseReady())
        {
            BL_F401_Lock();
            if (modified) BL_F401_InvalidateCaches();
            return false;
        }

        BL_F401_ClearStatus();
        FLASH->CR &= ~(FLASH_CR_SNB | FLASH_CR_PSIZE | FLASH_CR_SER | FLASH_CR_PG);
        FLASH->CR |= FLASH_CR_PSIZE_1 |
                     FLASH_CR_SER |
                     (sector << FLASH_CR_SNB_Pos);
        FLASH->CR |= FLASH_CR_STRT;
        modified = true;

        if (!BL_F401_WaitEraseReady())
        {
            FLASH->CR &= ~FLASH_CR_SER;
            BL_F401_Lock();
            if (modified) BL_F401_InvalidateCaches();
            return false;
        }

        FLASH->CR &= ~FLASH_CR_SER;
        if (BL_F401_HasError())
        {
            BL_F401_Lock();
            if (modified) BL_F401_InvalidateCaches();
            return false;
        }
    }

    BL_F401_Lock();
    if (modified) BL_F401_InvalidateCaches();
    return true;
}

static bool BL_F401_WriteRange(uint32_t address, const uint8_t *data,
                               uint32_t length, bool metadata)
{
    uint32_t offset = 0U;
    bool modified = false;

    if (data == NULL || !BL_F401_IsRangeValid(address, length, metadata) ||
        ((address & (BL_F401_WORD_SIZE - 1U)) != 0U))
    {
        return false;
    }

    if (!BL_F401_WaitReady()) return false;
    BL_F401_Unlock();
    if ((FLASH->CR & FLASH_CR_LOCK) != 0U) return false;

    while (offset < length)
    {
        uint32_t word = 0xFFFFFFFFUL;
        uint32_t remaining = length - offset;
        uint32_t count = (remaining >= BL_F401_WORD_SIZE)
                       ? BL_F401_WORD_SIZE : remaining;
        uint32_t i;

        for (i = 0U; i < count; ++i)
        {
            word &= ~(0xFFUL << (i * 8U));
            word |= ((uint32_t)data[offset + i] << (i * 8U));
        }

        if (!BL_F401_WaitReady())
        {
            BL_F401_Lock();
            if (modified) BL_F401_InvalidateCaches();
            return false;
        }

        BL_F401_ClearStatus();
        FLASH->CR &= ~(FLASH_CR_PSIZE | FLASH_CR_SER);
        FLASH->CR |= FLASH_CR_PSIZE_1 | FLASH_CR_PG;
        modified = true;
        *(volatile uint32_t *)(address + offset) = word;

        if (!BL_F401_WaitReady())
        {
            FLASH->CR &= ~FLASH_CR_PG;
            BL_F401_Lock();
            if (modified) BL_F401_InvalidateCaches();
            return false;
        }

        FLASH->CR &= ~FLASH_CR_PG;
        if (BL_F401_HasError())
        {
            BL_F401_Lock();
            if (modified) BL_F401_InvalidateCaches();
            return false;
        }

        offset += count;
    }

    BL_F401_Lock();
    if (modified) BL_F401_InvalidateCaches();
    return true;
}

static bool BL_F401_VerifyRange(uint32_t address, const uint8_t *data,
                                uint32_t length, bool metadata)
{
    uint32_t i;
    if (data == NULL || !BL_F401_IsRangeValid(address, length, metadata))
        return false;
    for (i = 0U; i < length; ++i)
    {
        if (*(volatile const uint8_t *)(address + i) != data[i]) return false;
    }
    return true;
}

static bool BL_F401_IsErasedRange(uint32_t address, uint32_t length,
                                  bool metadata)
{
    uint32_t i;
    if (!BL_F401_IsRangeValid(address, length, metadata)) return false;
    for (i = 0U; i < length; ++i)
    {
        if (*(volatile const uint8_t *)(address + i) != 0xFFU) return false;
    }
    return true;
}

static bool BL_F401_ReadRange(uint32_t address, uint8_t *data,
                              uint32_t length, bool metadata)
{
    uint32_t i;
    if (data == NULL || !BL_F401_IsRangeValid(address, length, metadata))
        return false;
    for (i = 0U; i < length; ++i)
        data[i] = *(volatile const uint8_t *)(address + i);
    return true;
}

bool BL_Flash_Init(void)
{
    BL_F401_Unlock();
    if ((FLASH->CR & FLASH_CR_LOCK) != 0U) return false;
    BL_F401_Lock();
    return true;
}

bool BL_Flash_Erase(uint32_t address, uint32_t length)
{
    return BL_F401_EraseRange(address, length, false);
}

bool BL_Flash_Erase_MetaData(uint32_t address, uint32_t length)
{
    return BL_F401_EraseRange(address, length, true);
}

bool BL_Flash_Write(uint32_t address, const uint8_t *data, uint32_t length)
{
    return BL_F401_WriteRange(address, data, length, false);
}

bool BL_Flash_Write_MetaData(uint32_t address, const uint8_t *data, uint32_t length)
{
    return BL_F401_WriteRange(address, data, length, true);
}

bool BL_Flash_Verify(uint32_t address, const uint8_t *data, uint32_t length)
{
    return BL_F401_VerifyRange(address, data, length, false);
}

bool BL_Flash_Verify_MetaData(uint32_t address, const uint8_t *data, uint32_t length)
{
    return BL_F401_VerifyRange(address, data, length, true);
}

bool BL_Flash_IsErased(uint32_t address, uint32_t length)
{
    return BL_F401_IsErasedRange(address, length, false);
}

bool BL_Flash_IsErased_MetaData(uint32_t address, uint32_t length)
{
    return BL_F401_IsErasedRange(address, length, true);
}

bool BL_Flash_Read(uint32_t address, uint8_t *data, uint32_t length)
{
    return BL_F401_ReadRange(address, data, length, false);
}

bool BL_Flash_Read_MetaData(uint32_t address, uint8_t *data, uint32_t length)
{
    return BL_F401_ReadRange(address, data, length, true);
}

uint16_t BL_Flash_CalculateCRC(uint32_t address, uint32_t length)
{
    uint32_t i;
    uint8_t bit;
    uint16_t crc = BL_FLASH_CRC16_INITIAL;

    if (!BL_F401_IsAppRange(address, length)) return 0U;

    for (i = 0U; i < length; ++i)
    {
        crc ^= (uint16_t)((uint16_t)(*(volatile const uint8_t *)(address + i)) << 8U);
        for (bit = 0U; bit < 8U; ++bit)
        {
            crc = ((crc & 0x8000U) != 0U)
                ? (uint16_t)((crc << 1U) ^ BL_FLASH_CRC16_POLYNOMIAL)
                : (uint16_t)(crc << 1U);
        }
    }
    return crc;
}
