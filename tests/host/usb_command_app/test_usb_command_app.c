#include "usb/app/usb_command_app.h"
#include "swd/swd.h"
#include "swd/mem/swd_mem.h"
#include "swd/program/swd_program.h"
#include "storage/ram/storage_ram.h"
#include "target/target_registry.h"
#include "target/target_validation.h"
#include "target/package/target_package_reader.h"
#include "target/cortex_m/cortex_m_core.h"
#include "target/stm32/stm32g0/stm32g0_target.h"
#include "target/stm32/stm32f4/stm32f4_target.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/*
 * The command-app unit tests exercise protocol dispatch and payload encoding.
 * Hardware/SWD/programming operations are stubbed so host tests never touch
 * target peripherals or perform destructive Flash actions.
 */
const Target_Flash_t STM32G0_FlashTarget = {0};
const Target_Flash_t STM32F4_FlashTarget = {0};

static SWD_Status_t g_swd_status = SWD_STATUS_HW_ERROR;
static char g_swd_calls[16];
static uint32_t g_swd_call_count;

static SWD_Status_t RecordSwd(char call)
{
    if (g_swd_call_count < (sizeof(g_swd_calls) - 1U))
        g_swd_calls[g_swd_call_count++] = call;
    return g_swd_status;
}

SWD_Status_t SWD_Init(void) { return RecordSwd('I'); }
SWD_Status_t SWD_Connect(void) { return RecordSwd('C'); }
SWD_Status_t SWD_ReadDPIDCODE(uint32_t *idcode) { *idcode = 0U; return RecordSwd('D'); }
SWD_Status_t SWD_RequestDebugSystemPower(void) { return RecordSwd('P'); }
SWD_Status_t SWD_Mem_Init(void) { return g_swd_status; }
SWD_Status_t CortexM_Halt(void) { return SWD_STATUS_HW_ERROR; }
SWD_Status_t CortexM_ResetAndRun(void) { return SWD_STATUS_HW_ERROR; }

Storage_Status_t Storage_Ram_Init(Storage_t *storage,
    Storage_RamContext_t *context, const void *data, uint32_t capacity_bytes)
{
    (void)storage; (void)context; (void)data; (void)capacity_bytes;
    return STORAGE_STATUS_INVALID_ARGUMENT;
}

Target_PackageReaderStatus_t Target_PackageReader_Open(
    Target_PackageReader_t *reader, const Storage_t *storage,
    uint32_t package_base, Target_PackageReaderReport_t *report)
{
    (void)reader; (void)storage; (void)package_base; (void)report;
    return TARGET_PACKAGE_READER_INVALID_ARGUMENT;
}

Target_PackageReaderStatus_t Target_PackageReader_ReadImage(
    const Target_PackageReader_t *reader, uint32_t image_offset,
    uint8_t *buffer, uint32_t length, Storage_Status_t *source_status)
{
    (void)reader; (void)image_offset; (void)buffer; (void)length;
    if (source_status != NULL) *source_status = STORAGE_STATUS_INVALID_ARGUMENT;
    return TARGET_PACKAGE_READER_INVALID_ARGUMENT;
}

const Target_Flash_t *Target_Registry_Find(
    uint16_t vendor_id, uint16_t family_id, uint16_t algorithm_id)
{
    (void)vendor_id; (void)family_id; (void)algorithm_id;
    return NULL;
}

SWD_Status_t Target_ValidatePackageMetadata(
    const Target_Flash_t *target, const Target_PackageHeader_t *metadata,
    Target_ValidationReport_t *report)
{
    (void)target; (void)metadata; (void)report;
    return SWD_STATUS_INVALID_PARAM;
}

SWD_Status_t SWD_Program_PackageReaderWithProgress(
    const Target_PackageReader_t *reader, uint32_t *workspace,
    uint32_t workspace_size_bytes, uint32_t *mismatches,
    SWD_Program_ProgressCb_t callback, void *context,
    Target_ValidationReport_t *validation_report,
    SWD_Program_Report_t *program_report)
{
    (void)reader; (void)workspace; (void)workspace_size_bytes;
    (void)mismatches; (void)callback; (void)context;
    (void)validation_report; (void)program_report;
    return SWD_STATUS_INVALID_PARAM;
}

static uint32_t ReadU32(const uint8_t *data)
{
    return (uint32_t)data[0] |
           ((uint32_t)data[1] << 8U) |
           ((uint32_t)data[2] << 16U) |
           ((uint32_t)data[3] << 24U);
}

static USB_CommandStatus_t ProvideTargetInfo(
    void *context, USB_CommandTargetInfo_t *info)
{
    uint32_t *calls = (uint32_t *)context;
    (*calls)++;
    info->vendor_id = 0x0020U;
    info->family_id = 0x0001U;
    info->algorithm_id = 0x0002U;
    info->runtime.dp_idcode = 0x0BC11477UL;
    info->runtime.cpuid = 0x410CC601UL;
    info->runtime.dbg_idcode = 0x10016466UL;
    info->runtime.device_id = 0x0466UL;
    info->runtime.revision_id = 0x1001UL;
    info->runtime.flash_size_bytes = 32UL * 1024UL;
    info->runtime.sram_start_address = 0x20000000UL;
    info->runtime.sram_size_bytes = 8UL * 1024UL;
    return USB_COMMAND_STATUS_OK;
}

static void TestInfoCommand(void)
{
    USB_CommandApp_t app;
    uint8_t response[USB_COMMAND_MAX_PAYLOAD];
    uint16_t response_length = 0U;

    USB_CommandApp_Init(&app, 1U, 2U, 345U, NULL, NULL);
    assert(USB_CommandApp_Dispatch(&app, USB_COMMAND_INFO, NULL, 0U,
        response, sizeof(response), &response_length) == USB_COMMAND_STATUS_OK);
    assert(response_length == 17U);
    assert(memcmp(response, "PM01", 4U) == 0);
    assert(response[4] == USB_COMMAND_PROTOCOL_VERSION);
    assert(ReadU32(&response[5]) == 1U);
    assert(ReadU32(&response[9]) == 2U);
    assert(ReadU32(&response[13]) == 345U);
}

static void TestTargetInfoCommand(void)
{
    USB_CommandApp_t app;
    USB_CommandTargetInfo_t unused;
    uint8_t response[USB_COMMAND_MAX_PAYLOAD];
    uint16_t response_length = 0U;
    uint32_t provider_calls = 0U;
    (void)unused;

    USB_CommandApp_Init(&app, 1U, 0U, 1U, ProvideTargetInfo, &provider_calls);
    assert(USB_CommandApp_Dispatch(&app, USB_COMMAND_TARGET_INFO, NULL, 0U,
        response, sizeof(response), &response_length) == USB_COMMAND_STATUS_OK);
    assert(provider_calls == 1U);
    assert(response_length == 38U);
    assert(response[0] == 0x20U && response[1] == 0x00U);
    assert(response[2] == 0x01U && response[3] == 0x00U);
    assert(response[4] == 0x02U && response[5] == 0x00U);
    assert(ReadU32(&response[6]) == 0x0BC11477UL);
    assert(ReadU32(&response[10]) == 0x410CC601UL);
    assert(ReadU32(&response[14]) == 0x10016466UL);
    assert(ReadU32(&response[18]) == 0x0466UL);
    assert(ReadU32(&response[22]) == 0x1001UL);
    assert(ReadU32(&response[26]) == 32UL * 1024UL);
    assert(ReadU32(&response[30]) == 0x20000000UL);
    assert(ReadU32(&response[34]) == 8UL * 1024UL);
}

static void TestTargetNotReadyAndInvalidRequests(void)
{
    USB_CommandApp_t app;
    uint8_t response[USB_COMMAND_MAX_PAYLOAD];
    uint8_t request = 0xAAU;
    uint16_t response_length = 99U;

    USB_CommandApp_Init(&app, 1U, 0U, 1U, NULL, NULL);
    assert(USB_CommandApp_Dispatch(&app, USB_COMMAND_TARGET_INFO, NULL, 0U,
        response, sizeof(response), &response_length) == USB_COMMAND_STATUS_NOT_READY);
    assert(response_length == 0U);

    assert(USB_CommandApp_Dispatch(&app, USB_COMMAND_INFO, &request, 1U,
        response, sizeof(response), &response_length) == USB_COMMAND_STATUS_INVALID_LENGTH);
    assert(response_length == 0U);

    assert(USB_CommandApp_Dispatch(&app, 0x55U, NULL, 0U,
        response, sizeof(response), &response_length) == USB_COMMAND_STATUS_INVALID_COMMAND);
    assert(USB_CommandApp_Dispatch(NULL, USB_COMMAND_INFO, NULL, 0U,
        response, sizeof(response), &response_length) == USB_COMMAND_STATUS_INVALID_ARGUMENT);
}

/* DPIDR follows connect, and every command starts a new SWD session. */
static void TestSwdSessionIsReestablished(void)
{
    USB_CommandApp_t app;
    uint8_t response[USB_COMMAND_MAX_PAYLOAD];
    uint16_t response_length = 0U;

    USB_CommandApp_Init(&app, 1U, 0U, 1U, NULL, NULL);
    g_swd_status = SWD_STATUS_OK;
    g_swd_call_count = 0U;

    (void)USB_CommandApp_Dispatch(&app, USB_COMMAND_RESET_TARGET, NULL, 0U,
        response, sizeof(response), &response_length);
    (void)USB_CommandApp_Dispatch(&app, USB_COMMAND_RESET_TARGET, NULL, 0U,
        response, sizeof(response), &response_length);

    g_swd_calls[g_swd_call_count] = '\0';
    assert(strcmp(g_swd_calls, "ICDPICDP") == 0);
    g_swd_status = SWD_STATUS_HW_ERROR;
}

int main(void)
{
    TestSwdSessionIsReestablished();
    TestInfoCommand();
    TestTargetInfoCommand();
    TestTargetNotReadyAndInvalidRequests();
    puts("USB command application tests: PASS");
    return 0;
}
