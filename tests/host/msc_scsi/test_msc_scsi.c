#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../../../Drivers/usb/class/msc/msc_scsi.h"
#include "../../../Drivers/storage/ram/storage_ram.h"

static void PutBe32(uint8_t *p, uint32_t value)
{
    p[0] = (uint8_t)(value >> 24);
    p[1] = (uint8_t)(value >> 16);
    p[2] = (uint8_t)(value >> 8);
    p[3] = (uint8_t)value;
}

static void TestInquiryAndCapacity(void)
{
    uint8_t media[4096] = {0U};
    uint8_t in[64] = {0U};
    uint8_t inquiry[6] = {0x12U, 0U, 0U, 0U, 36U, 0U};
    uint8_t capacity[10] = {0x25U};
    Storage_t storage;
    Storage_RamContext_t ram;
    MscScsi_t scsi;
    MscScsi_Result_t result;

    assert(Storage_Ram_InitWritable(&storage, &ram, media, sizeof(media)) ==
           STORAGE_STATUS_OK);
    assert(MscScsi_Init(&scsi, &storage, 1U) == STORAGE_STATUS_OK);

    result = MscScsi_Execute(&scsi, inquiry, sizeof(inquiry),
                             NULL, 0U, in, sizeof(in));
    assert(result.status == MSC_SCSI_STATUS_GOOD);
    assert(result.data_in_length == 36U);
    assert(memcmp(&in[8], "PROGMATE", 8U) == 0);

    result = MscScsi_Execute(&scsi, capacity, sizeof(capacity),
                             NULL, 0U, in, sizeof(in));
    assert(result.status == MSC_SCSI_STATUS_GOOD);
    assert(in[3] == 7U);
    assert(in[6] == 2U && in[7] == 0U);
}

static void TestReadWriteAndBounds(void)
{
    uint8_t media[4096] = {0U};
    uint8_t out[512];
    uint8_t in[512];
    uint8_t write10[10] = {0x2AU};
    uint8_t read10[10] = {0x28U};
    Storage_t storage;
    Storage_RamContext_t ram;
    MscScsi_t scsi;
    MscScsi_Result_t result;

    for (uint32_t i = 0U; i < sizeof(out); ++i)
        out[i] = (uint8_t)(i ^ 0x5AU);

    assert(Storage_Ram_InitWritable(&storage, &ram, media, sizeof(media)) ==
           STORAGE_STATUS_OK);
    assert(MscScsi_Init(&scsi, &storage, 1U) == STORAGE_STATUS_OK);

    PutBe32(&write10[2], 2U);
    write10[8] = 1U;
    result = MscScsi_Execute(&scsi, write10, sizeof(write10),
                             out, sizeof(out), NULL, 0U);
    assert(result.status == MSC_SCSI_STATUS_GOOD);
    assert(result.data_in_length == 512U);

    PutBe32(&read10[2], 2U);
    read10[8] = 1U;
    result = MscScsi_Execute(&scsi, read10, sizeof(read10),
                             NULL, 0U, in, sizeof(in));
    assert(result.status == MSC_SCSI_STATUS_GOOD);
    assert(result.data_in_length == 512U);
    assert(memcmp(in, out, sizeof(in)) == 0);

    PutBe32(&read10[2], 8U);
    result = MscScsi_Execute(&scsi, read10, sizeof(read10),
                             NULL, 0U, in, sizeof(in));
    assert(result.status == MSC_SCSI_STATUS_CHECK_CONDITION);
    assert(scsi.sense.asc == 0x21U);
}

static void TestSenseAndReadOnly(void)
{
    static const uint8_t readonly_media[512] = {0U};
    uint8_t in[32];
    uint8_t write10[10] = {0x2AU};
    uint8_t request_sense[6] = {0x03U, 0U, 0U, 0U, 18U, 0U};
    Storage_t storage;
    Storage_RamContext_t ram;
    MscScsi_t scsi;
    MscScsi_Result_t result;

    assert(Storage_Ram_Init(&storage, &ram, readonly_media,
                            sizeof(readonly_media)) == STORAGE_STATUS_OK);
    assert(MscScsi_Init(&scsi, &storage, 0U) == STORAGE_STATUS_OK);

    write10[8] = 1U;
    result = MscScsi_Execute(&scsi, write10, sizeof(write10),
                             in, sizeof(in), NULL, 0U);
    assert(result.status == MSC_SCSI_STATUS_CHECK_CONDITION);
    assert(scsi.sense.sense_key == 0x07U);

    result = MscScsi_Execute(&scsi, request_sense, sizeof(request_sense),
                             NULL, 0U, in, sizeof(in));
    assert(result.status == MSC_SCSI_STATUS_GOOD);
    assert(in[2] == 0x07U);
    assert(scsi.sense.sense_key == 0U);
}

int main(void)
{
    TestInquiryAndCapacity();
    TestReadWriteAndBounds();
    TestSenseAndReadOnly();
    puts("MSC SCSI host tests: PASS");
    return 0;
}
