#include "bl_flash.h"
#include "stm32f401xc.h"

#include <stddef.h>

#define BL_FLASH_KEY1              (0x45670123UL)
#define BL_FLASH_KEY2              (0xCDEF89ABUL)
#define BL_FLASH_IDLE_TIMEOUT_MS     (10UL)
#define BL_FLASH_PROGRAM_TIMEOUT_MS  (10UL)
#define BL_FLASH_ERASE_TIMEOUT_MS    (3000UL)

/* F401 status flags are write-one-to-clear. */
#define BL_FLASH_ERROR_FLAGS       (FLASH_SR_OPERR  | FLASH_SR_WRPERR | \
                                    FLASH_SR_PGAERR | FLASH_SR_PGPERR | \
                                    FLASH_SR_PGSERR | FLASH_SR_RDERR)
#define BL_FLASH_CLEAR_FLAGS       (FLASH_SR_EOP | BL_FLASH_ERROR_FLAGS)

static void BL_Flash_EnableCycleCounter(void)
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0U;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
}

static bool BL_Flash_WaitWhileBusy(uint32_t timeout_ms)
{
    uint32_t start;
    uint32_t timeout_cycles;
    uint32_t core_clock_hz = SystemCoreClock;

    if ((DWT->CTRL & DWT_CTRL_CYCCNTENA_Msk) == 0U)
        BL_Flash_EnableCycleCounter();

    if (core_clock_hz < 1000000UL)
        core_clock_hz = 16000000UL;

    timeout_cycles = (core_clock_hz / 1000UL) * timeout_ms;
    start = DWT->CYCCNT;

    while ((FLASH->SR & FLASH_SR_BSY) != 0U)
    {
        if ((uint32_t)(DWT->CYCCNT - start) >= timeout_cycles)
            return false;
    }
    return true;
}

static void BL_Flash_ClearStatusFlags(void)
{
    FLASH->SR = BL_FLASH_CLEAR_FLAGS;
}

static bool BL_Flash_HasError(void)
{
    return ((FLASH->SR & BL_FLASH_ERROR_FLAGS) != 0U);
}

static bool BL_Flash_Unlock(void)
{
    if ((FLASH->CR & FLASH_CR_LOCK) != 0U)
    {
        FLASH->KEYR = BL_FLASH_KEY1;
        FLASH->KEYR = BL_FLASH_KEY2;
    }
    return ((FLASH->CR & FLASH_CR_LOCK) == 0U);
}

static void BL_Flash_Lock(void)
{
    FLASH->CR |= FLASH_CR_LOCK;
}

static bool BL_Flash_IsRangeValid(uint32_t address, uint32_t length,
                                  uint32_t region_start, uint32_t region_size)
{
    uint32_t region_end;
    if (length == 0U) return false;
    if (region_size == 0U) return false;
    region_end = region_start + region_size - 1U;
    if ((address < region_start) || (address > region_end)) return false;
    if ((length - 1U) > (region_end - address)) return false;
    return true;
}

static bool BL_Flash_GetSector(uint32_t address, uint32_t *sector)
{
    if (sector == NULL) return false;
    if ((address >= 0x08000000UL) && (address <= 0x08003FFFUL)) *sector = 0U;
    else if ((address >= 0x08004000UL) && (address <= 0x08007FFFUL)) *sector = 1U;
    else if ((address >= 0x08008000UL) && (address <= 0x0800BFFFUL)) *sector = 2U;
    else if ((address >= 0x0800C000UL) && (address <= 0x0800FFFFUL)) *sector = 3U;
    else if ((address >= 0x08010000UL) && (address <= 0x0801FFFFUL)) *sector = 4U;
    else if ((address >= 0x08020000UL) && (address <= 0x0803FFFFUL)) *sector = 5U;
    else return false;
    return true;
}

static bool BL_Flash_EraseSector(uint32_t sector)
{
    if (sector > BL_FLASH_SECTOR_METADATA) return false;
    if (!BL_Flash_WaitWhileBusy(BL_FLASH_IDLE_TIMEOUT_MS)) return false;

    BL_Flash_ClearStatusFlags();
    FLASH->CR &= ~(FLASH_CR_SER | FLASH_CR_SNB | FLASH_CR_PG | FLASH_CR_PSIZE);
    /* 32-bit parallelism is valid for the board's 3.3 V supply. */
    FLASH->CR |= FLASH_CR_PSIZE_1 | FLASH_CR_SER |
                 ((sector << FLASH_CR_SNB_Pos) & FLASH_CR_SNB);
    FLASH->CR |= FLASH_CR_STRT;

    if (!BL_Flash_WaitWhileBusy(BL_FLASH_ERASE_TIMEOUT_MS))
    {
        FLASH->CR &= ~FLASH_CR_SER;
        return false;
    }

    FLASH->CR &= ~FLASH_CR_SER;
    return !BL_Flash_HasError();
}

static bool BL_Flash_EraseRange(uint32_t address, uint32_t length,
                                uint32_t region_start, uint32_t region_size)
{
    uint32_t first_sector, last_sector, sector;
    uint32_t end_address;

    if (!BL_Flash_IsRangeValid(address, length, region_start, region_size))
        return false;
    end_address = address + length - 1U;
    if (!BL_Flash_GetSector(address, &first_sector) ||
        !BL_Flash_GetSector(end_address, &last_sector))
        return false;

    if (!BL_Flash_Unlock()) return false;
    for (sector = first_sector; sector <= last_sector; ++sector)
    {
        if (!BL_Flash_EraseSector(sector))
        {
            BL_Flash_Lock();
            return false;
        }
    }
    BL_Flash_Lock();
    return true;
}

static bool BL_Flash_ProgramBytes(uint32_t address, const uint8_t *data,
                                  uint32_t length, uint32_t region_start,
                                  uint32_t region_size)
{
    uint32_t i;
    if ((data == NULL) ||
        !BL_Flash_IsRangeValid(address, length, region_start, region_size))
        return false;
    if (!BL_Flash_Unlock()) return false;

    for (i = 0U; i < length; ++i)
    {
        if (!BL_Flash_WaitWhileBusy(BL_FLASH_PROGRAM_TIMEOUT_MS))
        {
            BL_Flash_Lock();
            return false;
        }

        BL_Flash_ClearStatusFlags();
        /* PSIZE=00 selects byte programming on STM32F401. */
        FLASH->CR &= ~(FLASH_CR_PSIZE | FLASH_CR_SER | FLASH_CR_PG);
        FLASH->CR |= FLASH_CR_PG;
        *(volatile uint8_t *)(address + i) = data[i];

        if (!BL_Flash_WaitWhileBusy(BL_FLASH_PROGRAM_TIMEOUT_MS))
        {
            FLASH->CR &= ~FLASH_CR_PG;
            BL_Flash_Lock();
            return false;
        }

        FLASH->CR &= ~FLASH_CR_PG;
        if (BL_Flash_HasError() ||
            (*(volatile const uint8_t *)(address + i) != data[i]))
        {
            BL_Flash_Lock();
            return false;
        }
    }

    BL_Flash_Lock();
    return true;
}

bool BL_Flash_Init(void)
{
    if (!BL_Flash_WaitWhileBusy(BL_FLASH_IDLE_TIMEOUT_MS)) return false;
    BL_Flash_ClearStatusFlags();
    BL_Flash_Lock();
    return true;
}

bool BL_Flash_Erase(uint32_t address, uint32_t length)
{
    return BL_Flash_EraseRange(address, length,
                               BL_APP_START_ADDRESS, BL_APP_SIZE);
}

bool BL_Flash_Erase_MetaData(uint32_t address, uint32_t length)
{
    /*
     * Any non-empty range in the metadata region erases physical sector 5
     * (128 KiB). No other logical data may be stored in this sector.
     */
    if (!BL_Flash_IsRangeValid(address, length,
                               BL_METADATA_START_ADDRESS, BL_METADATA_SIZE))
        return false;
    return BL_Flash_EraseRange(BL_METADATA_START_ADDRESS, BL_METADATA_SIZE,
                               BL_METADATA_START_ADDRESS, BL_METADATA_SIZE);
}

bool BL_Flash_Write(uint32_t address, const uint8_t *data, uint32_t length)
{
    return BL_Flash_ProgramBytes(address, data, length,
                                 BL_APP_START_ADDRESS, BL_APP_SIZE);
}

bool BL_Flash_Write_MetaData(uint32_t address, const uint8_t *data,
                             uint32_t length)
{
    return BL_Flash_ProgramBytes(address, data, length,
                                 BL_METADATA_START_ADDRESS, BL_METADATA_SIZE);
}

static bool BL_Flash_VerifyRange(uint32_t address, const uint8_t *data,
                                 uint32_t length, uint32_t region_start,
                                 uint32_t region_size)
{
    uint32_t i;
    if ((data == NULL) ||
        !BL_Flash_IsRangeValid(address, length, region_start, region_size))
        return false;
    for (i = 0U; i < length; ++i)
    {
        if (*(volatile const uint8_t *)(address + i) != data[i]) return false;
    }
    return true;
}

bool BL_Flash_Verify(uint32_t address, const uint8_t *data, uint32_t length)
{
    return BL_Flash_VerifyRange(address, data, length,
                                BL_APP_START_ADDRESS, BL_APP_SIZE);
}

bool BL_Flash_Verify_MetaData(uint32_t address, const uint8_t *data,
                              uint32_t length)
{
    return BL_Flash_VerifyRange(address, data, length,
                                BL_METADATA_START_ADDRESS, BL_METADATA_SIZE);
}

static bool BL_Flash_IsErasedRange(uint32_t address, uint32_t length,
                                   uint32_t region_start, uint32_t region_size)
{
    uint32_t i;
    if (!BL_Flash_IsRangeValid(address, length, region_start, region_size))
        return false;
    for (i = 0U; i < length; ++i)
    {
        if (*(volatile const uint8_t *)(address + i) != 0xFFU) return false;
    }
    return true;
}

bool BL_Flash_IsErased(uint32_t address, uint32_t length)
{
    return BL_Flash_IsErasedRange(address, length,
                                  BL_APP_START_ADDRESS, BL_APP_SIZE);
}

bool BL_Flash_IsErased_MetaData(uint32_t address, uint32_t length)
{
    return BL_Flash_IsErasedRange(address, length,
                                  BL_METADATA_START_ADDRESS, BL_METADATA_SIZE);
}

static bool BL_Flash_ReadRange(uint32_t address, uint8_t *data,
                               uint32_t length, uint32_t region_start,
                               uint32_t region_size)
{
    uint32_t i;
    if ((data == NULL) ||
        !BL_Flash_IsRangeValid(address, length, region_start, region_size))
        return false;
    for (i = 0U; i < length; ++i)
        data[i] = *(volatile const uint8_t *)(address + i);
    return true;
}

bool BL_Flash_Read(uint32_t address, uint8_t *data, uint32_t length)
{
    return BL_Flash_ReadRange(address, data, length,
                              BL_APP_START_ADDRESS, BL_APP_SIZE);
}

bool BL_Flash_Read_MetaData(uint32_t address, uint8_t *data, uint32_t length)
{
    return BL_Flash_ReadRange(address, data, length,
                              BL_METADATA_START_ADDRESS, BL_METADATA_SIZE);
}

uint16_t BL_Flash_CalculateCRC(uint32_t address, uint32_t length)
{
    uint16_t crc = BL_FLASH_CRC16_INITIAL;
    uint8_t data;
    uint8_t bit;

    if (!BL_Flash_IsRangeValid(address, length,
                               BL_APP_START_ADDRESS, BL_APP_SIZE))
        return 0U;

    while (length-- > 0U)
    {
        data = *(volatile const uint8_t *)address++;
        crc ^= (uint16_t)((uint16_t)data << 8U);
        for (bit = 0U; bit < 8U; ++bit)
        {
            if ((crc & 0x8000U) != 0U)
                crc = (uint16_t)((crc << 1U) ^ BL_FLASH_CRC16_POLYNOMIAL);
            else
                crc = (uint16_t)(crc << 1U);
        }
    }
    return crc;
}
