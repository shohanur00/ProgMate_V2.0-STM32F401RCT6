#include <assert.h>
/* Host-only boundary and overflow tests for the F401 sector map. */
#include <stdint.h>
#include <stdio.h>

#include "bl_flash_f401_geometry.h"

static void test_sector_boundaries(void)
{
    assert(BL_F401_FlashSectorForAddress(0x08000000UL) == 0U);
    assert(BL_F401_FlashSectorForAddress(0x08003FFFUL) == 0U);
    assert(BL_F401_FlashSectorForAddress(0x08004000UL) == 1U);
    assert(BL_F401_FlashSectorForAddress(0x08008000UL) == 2U);
    assert(BL_F401_FlashSectorForAddress(0x0800C000UL) == 3U);
    assert(BL_F401_FlashSectorForAddress(0x08010000UL) == 4U);
    assert(BL_F401_FlashSectorForAddress(0x08020000UL) == 5U);
    assert(BL_F401_FlashSectorForAddress(0x0803FFFFUL) == 5U);
    assert(BL_F401_FlashSectorForAddress(0x08040000UL) == BL_F401_SECTOR_INVALID);
}

static void test_application_erase_range(void)
{
    uint32_t first = 99U, last = 99U;

    assert(BL_F401_FlashGetEraseSectorRange(
        0x08004000UL, 16UL * 1024UL, false, &first, &last));
    assert(first == 1U && last == 1U);

    assert(BL_F401_FlashGetEraseSectorRange(
        0x08004000UL, 112UL * 1024UL, false, &first, &last));
    assert(first == 1U && last == 4U);

    assert(!BL_F401_FlashGetEraseSectorRange(
        0x08000000UL, 16UL * 1024UL, false, &first, &last));
    assert(!BL_F401_FlashGetEraseSectorRange(
        0x08004000UL, 4U, false, &first, &last));
    assert(!BL_F401_FlashGetEraseSectorRange(
        0x08004004UL, 16UL * 1024UL - 4U, false, &first, &last));
    assert(!BL_F401_FlashGetEraseSectorRange(
        0x0801F000UL, 8192U, false, &first, &last));
    assert(!BL_F401_FlashGetEraseSectorRange(
        0x08004000UL, 112UL * 1024UL + 1U, false, &first, &last));
}

static void test_metadata_erase_range(void)
{
    uint32_t first = 99U, last = 99U;

    assert(BL_F401_FlashGetEraseSectorRange(
        0x08020000UL, 128UL * 1024UL, true, &first, &last));
    assert(first == 5U && last == 5U);

    assert(!BL_F401_FlashGetEraseSectorRange(
        0x0801F000UL, 4096U, true, &first, &last));
    assert(!BL_F401_FlashGetEraseSectorRange(
        0x08020000UL, 4U, true, &first, &last));
    assert(!BL_F401_FlashGetEraseSectorRange(
        0x08020000UL, 128UL * 1024UL + 1U, true, &first, &last));
}

static void test_invalid_ranges(void)
{
    uint32_t first = 99U, last = 99U;

    assert(!BL_F401_FlashGetEraseSectorRange(
        0x08004000UL, 0U, false, &first, &last));
    assert(!BL_F401_FlashGetEraseSectorRange(
        0xFFFFFFF0UL, 64U, false, &first, &last));
    assert(!BL_F401_FlashGetEraseSectorRange(
        0x08004000UL, 16U, false, NULL, &last));
}

int main(void)
{
    test_sector_boundaries();
    test_application_erase_range();
    test_metadata_erase_range();
    test_invalid_ranges();
    puts("F401 Flash geometry tests: PASS");
    return 0;
}
