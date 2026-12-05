#include "usb_command_app.h"

#include <stddef.h>
#include <string.h>

#include "swd/swd.h"
#include "swd/mem/swd_mem.h"
#include "swd/program/swd_program.h"
#include "target/cortex_m/cortex_m_core.h"
#include "target/target_registry.h"
#include "target/target_validation.h"
#include "target/stm32/stm32g0/stm32g0_target.h"
#include "target/stm32/stm32f4/stm32f4_target.h"

#define USB_COMMAND_APP_INFO_DATA_SIZE       17U
#define USB_COMMAND_APP_TARGET_INFO_SIZE    38U
#define USB_COMMAND_APP_WORKSPACE_BYTES     1024U

static uint8_t s_upload_buffer[USB_COMMAND_APP_UPLOAD_CAPACITY];

static void USB_CommandApp_WriteU16(uint8_t *destination, uint16_t value)
{
    destination[0] = (uint8_t)value;
    destination[1] = (uint8_t)(value >> 8U);
}

static void USB_CommandApp_WriteU32(uint8_t *destination, uint32_t value)
{
    destination[0] = (uint8_t)value;
    destination[1] = (uint8_t)(value >> 8U);
    destination[2] = (uint8_t)(value >> 16U);
    destination[3] = (uint8_t)(value >> 24U);
}

static uint32_t USB_CommandApp_ReadU32(const uint8_t *source)
{
    return (uint32_t)source[0] |
           ((uint32_t)source[1] << 8U) |
           ((uint32_t)source[2] << 16U) |
           ((uint32_t)source[3] << 24U);
}

static USB_CommandStatus_t USB_CommandApp_EnsureSwd(USB_CommandApp_t *app)
{
    SWD_Status_t status;
    uint32_t dpidr = 0U;

    /* Reconnect for every command: the target may have been unplugged,
     * swapped or reset since the previous one. */
    app->swd_ready = 0U;

    status = SWD_Init();
    if (status != SWD_STATUS_OK) return USB_COMMAND_STATUS_NOT_READY;

    status = SWD_Connect();
    if (status != SWD_STATUS_OK) return USB_COMMAND_STATUS_NOT_READY;

    /* After a line reset, DPIDR must be read before any other access. */
    status = SWD_ReadDPIDCODE(&dpidr);
    if (status != SWD_STATUS_OK) return USB_COMMAND_STATUS_NOT_READY;

    status = SWD_RequestDebugSystemPower();
    if (status != SWD_STATUS_OK) return USB_COMMAND_STATUS_NOT_READY;

    status = SWD_Mem_Init();
    if (status != SWD_STATUS_OK) return USB_COMMAND_STATUS_NOT_READY;

    app->swd_ready = 1U;
    return USB_COMMAND_STATUS_OK;
}

static const Target_Flash_t *USB_CommandApp_FindLiveTarget(
    USB_CommandApp_t *app, Target_RuntimeInfo_t *runtime)
{
    static const Target_Flash_t * const targets[] = {
        &STM32F4_FlashTarget,
        &STM32G0_FlashTarget
    };
    uint32_t i;

    if ((app == NULL) || (runtime == NULL) ||
        (USB_CommandApp_EnsureSwd(app) != USB_COMMAND_STATUS_OK))
        return NULL;

    for (i = 0U; i < (uint32_t)(sizeof(targets) / sizeof(targets[0])); ++i)
    {
        Target_RuntimeInfo_t candidate;
        const Target_Flash_t *target = targets[i];

        (void)memset(&candidate, 0, sizeof(candidate));
        if ((target != NULL) && (target->ops != NULL) &&
            (target->ops->read_identity != NULL) &&
            (target->ops->read_identity(target->context, &candidate) == SWD_STATUS_OK))
        {
            *runtime = candidate;
            return target;
        }
    }

    return NULL;
}

static USB_CommandStatus_t USB_CommandApp_Info(
    const USB_CommandApp_t *app,
    uint16_t request_length,
    uint8_t *response,
    uint16_t response_capacity,
    uint16_t *response_length)
{
    if (request_length != 0U) return USB_COMMAND_STATUS_INVALID_LENGTH;
    if (response_capacity < USB_COMMAND_APP_INFO_DATA_SIZE)
        return USB_COMMAND_STATUS_INTERNAL_ERROR;

    response[0] = 'P';
    response[1] = 'M';
    response[2] = '0';
    response[3] = '1';
    response[4] = USB_COMMAND_PROTOCOL_VERSION;
    USB_CommandApp_WriteU32(&response[5], app->version_major);
    USB_CommandApp_WriteU32(&response[9], app->version_minor);
    USB_CommandApp_WriteU32(&response[13], app->version_build);
    *response_length = USB_COMMAND_APP_INFO_DATA_SIZE;
    return USB_COMMAND_STATUS_OK;
}

static USB_CommandStatus_t USB_CommandApp_TargetInfo(
    const USB_CommandApp_t *app,
    uint16_t request_length,
    uint8_t *response,
    uint16_t response_capacity,
    uint16_t *response_length)
{
    USB_CommandTargetInfo_t info;
    USB_CommandStatus_t status;
    uint8_t *out = response;

    if (request_length != 0U) return USB_COMMAND_STATUS_INVALID_LENGTH;
    if (app->target_info_provider == NULL)
        return USB_COMMAND_STATUS_NOT_READY;
    if (response_capacity < USB_COMMAND_APP_TARGET_INFO_SIZE)
        return USB_COMMAND_STATUS_INTERNAL_ERROR;

    (void)memset(&info, 0, sizeof(info));
    status = app->target_info_provider(app->target_info_context, &info);
    if (status != USB_COMMAND_STATUS_OK) return status;

    USB_CommandApp_WriteU16(&out[0], info.vendor_id);
    USB_CommandApp_WriteU16(&out[2], info.family_id);
    USB_CommandApp_WriteU16(&out[4], info.algorithm_id);
    USB_CommandApp_WriteU32(&out[6], info.runtime.dp_idcode);
    USB_CommandApp_WriteU32(&out[10], info.runtime.cpuid);
    USB_CommandApp_WriteU32(&out[14], info.runtime.dbg_idcode);
    USB_CommandApp_WriteU32(&out[18], info.runtime.device_id);
    USB_CommandApp_WriteU32(&out[22], info.runtime.revision_id);
    USB_CommandApp_WriteU32(&out[26], info.runtime.flash_size_bytes);
    USB_CommandApp_WriteU32(&out[30], info.runtime.sram_start_address);
    USB_CommandApp_WriteU32(&out[34], info.runtime.sram_size_bytes);
    *response_length = USB_COMMAND_APP_TARGET_INFO_SIZE;
    return USB_COMMAND_STATUS_OK;
}

static USB_CommandStatus_t USB_CommandApp_UploadBegin(
    USB_CommandApp_t *app, const uint8_t *request, uint16_t request_length)
{
    uint32_t package_size;

    if ((request == NULL) || (request_length != 4U))
        return USB_COMMAND_STATUS_INVALID_LENGTH;

    package_size = USB_CommandApp_ReadU32(request);
    if ((package_size < TARGET_PACKAGE_HEADER_SIZE) ||
        (package_size > USB_COMMAND_APP_UPLOAD_CAPACITY))
        return USB_COMMAND_STATUS_INVALID_ARGUMENT;

    app->upload_size = package_size;
    app->upload_received = 0U;
    app->upload_ready = 0U;
    (void)memset(&app->package_reader, 0, sizeof(app->package_reader));
    return USB_COMMAND_STATUS_OK;
}

static USB_CommandStatus_t USB_CommandApp_UploadData(
    USB_CommandApp_t *app, const uint8_t *request, uint16_t request_length)
{
    uint32_t offset;
    uint16_t data_length;

    if ((request == NULL) || (request_length <= 4U))
        return USB_COMMAND_STATUS_INVALID_LENGTH;
    if ((app->upload_size == 0U) || (app->upload_ready != 0U))
        return USB_COMMAND_STATUS_NOT_READY;

    offset = USB_CommandApp_ReadU32(request);
    data_length = (uint16_t)(request_length - 4U);

    if ((offset != app->upload_received) ||
        (offset > app->upload_size) ||
        ((uint32_t)data_length > (app->upload_size - offset)))
        return USB_COMMAND_STATUS_INVALID_ARGUMENT;

    (void)memcpy(&s_upload_buffer[offset], &request[4], data_length);
    app->upload_received += data_length;
    return USB_COMMAND_STATUS_OK;
}

static USB_CommandStatus_t USB_CommandApp_UploadEnd(
    USB_CommandApp_t *app, uint16_t request_length)
{
    Target_PackageReaderReport_t report;
    Target_PackageReaderStatus_t status;

    if (request_length != 0U) return USB_COMMAND_STATUS_INVALID_LENGTH;
    if ((app->upload_size == 0U) ||
        (app->upload_received != app->upload_size))
        return USB_COMMAND_STATUS_NOT_READY;

    if (Storage_Ram_Init(&app->upload_storage, &app->upload_ram_context,
                         s_upload_buffer, app->upload_size) != STORAGE_STATUS_OK)
        return USB_COMMAND_STATUS_INTERNAL_ERROR;

    status = Target_PackageReader_Open(&app->package_reader,
        &app->upload_storage, 0U, &report);
    if (status != TARGET_PACKAGE_READER_OK)
    {
        app->upload_ready = 0U;
        return USB_COMMAND_STATUS_INVALID_ARGUMENT;
    }

    if (app->package_reader.metadata.package_size != app->upload_size)
    {
        app->upload_ready = 0U;
        return USB_COMMAND_STATUS_INVALID_ARGUMENT;
    }

    app->upload_ready = 1U;
    return USB_COMMAND_STATUS_OK;
}

static USB_CommandStatus_t USB_CommandApp_Program(
    USB_CommandApp_t *app, uint16_t request_length,
    uint8_t *response, uint16_t response_capacity,
    uint16_t *response_length)
{
    uint32_t workspace[USB_COMMAND_APP_WORKSPACE_BYTES / sizeof(uint32_t)];
    uint32_t mismatches = 0xFFFFFFFFUL;
    Target_ValidationReport_t validation;
    SWD_Program_Report_t program_report;
    SWD_Status_t status;

    if (request_length != 0U) return USB_COMMAND_STATUS_INVALID_LENGTH;
    if (app->upload_ready == 0U) return USB_COMMAND_STATUS_NOT_READY;

    if (USB_CommandApp_EnsureSwd(app) != USB_COMMAND_STATUS_OK)
        return USB_COMMAND_STATUS_NOT_READY;

    status = SWD_Program_PackageReaderWithProgress(
        &app->package_reader, workspace, sizeof(workspace), &mismatches,
        NULL, NULL, &validation, &program_report);

    if (response_capacity >= 4U)
    {
        USB_CommandApp_WriteU32(response, mismatches);
        *response_length = 4U;
    }
    return (status == SWD_STATUS_OK) ?
        USB_COMMAND_STATUS_OK : USB_COMMAND_STATUS_OPERATION_FAILED;
}

static USB_CommandStatus_t USB_CommandApp_Verify(
    USB_CommandApp_t *app, uint16_t request_length,
    uint8_t *response, uint16_t response_capacity,
    uint16_t *response_length)
{
    uint32_t workspace[USB_COMMAND_APP_WORKSPACE_BYTES / sizeof(uint32_t)];
    uint32_t image_size;
    uint32_t program_size;
    uint32_t offset;
    uint32_t total_mismatches = 0U;
    const Target_PackageHeader_t *metadata;
    const Target_Flash_t *target;
    Target_ValidationReport_t validation;
    SWD_Status_t status;

    if (request_length != 0U) return USB_COMMAND_STATUS_INVALID_LENGTH;
    if (app->upload_ready == 0U) return USB_COMMAND_STATUS_NOT_READY;
    if (USB_CommandApp_EnsureSwd(app) != USB_COMMAND_STATUS_OK)
        return USB_COMMAND_STATUS_NOT_READY;

    metadata = &app->package_reader.metadata;
    target = Target_Registry_Find(metadata->target_vendor_id,
        metadata->target_family_id, metadata->algorithm_id);
    if ((target == NULL) || (target->ops == NULL) ||
        (target->ops->verify == NULL) || (target->program_unit_bytes == 0U))
        return USB_COMMAND_STATUS_INVALID_ARGUMENT;

    status = Target_ValidatePackageMetadata(target, metadata, &validation);
    if (status != SWD_STATUS_OK)
        return USB_COMMAND_STATUS_OPERATION_FAILED;

    status = CortexM_Halt();
    if (status != SWD_STATUS_OK)
        return USB_COMMAND_STATUS_OPERATION_FAILED;

    image_size = metadata->image_size;
    if (image_size > (UINT32_MAX - (target->program_unit_bytes - 1U)))
        return USB_COMMAND_STATUS_INVALID_ARGUMENT;
    program_size = ((image_size + target->program_unit_bytes - 1U) /
                    target->program_unit_bytes) * target->program_unit_bytes;

    for (offset = 0U; offset < program_size; )
    {
        uint32_t chunk = program_size - offset;
        uint32_t valid = 0U;
        uint32_t chunk_mismatches = 0U;
        Storage_Status_t source_status = STORAGE_STATUS_OK;

        if (chunk > sizeof(workspace)) chunk = sizeof(workspace);
        chunk -= chunk % target->program_unit_bytes;
        if (chunk == 0U) return USB_COMMAND_STATUS_INTERNAL_ERROR;

        (void)memset(workspace, target->erase_value, chunk);
        if (offset < image_size)
        {
            valid = image_size - offset;
            if (valid > chunk) valid = chunk;
            if (Target_PackageReader_ReadImage(&app->package_reader,
                    offset, (uint8_t *)workspace, valid,
                    &source_status) != TARGET_PACKAGE_READER_OK)
                return USB_COMMAND_STATUS_OPERATION_FAILED;
        }

        status = target->ops->verify(target->context,
            metadata->flash_start_address + offset,
            (const uint8_t *)workspace, chunk, &chunk_mismatches);
        if (status != SWD_STATUS_OK)
            return USB_COMMAND_STATUS_OPERATION_FAILED;

        total_mismatches += chunk_mismatches;
        offset += chunk;
    }

    if (response_capacity >= 4U)
    {
        USB_CommandApp_WriteU32(response, total_mismatches);
        *response_length = 4U;
    }
    return (total_mismatches == 0U) ?
        USB_COMMAND_STATUS_OK : USB_COMMAND_STATUS_OPERATION_FAILED;
}

static USB_CommandStatus_t USB_CommandApp_Erase(
    USB_CommandApp_t *app, uint16_t request_length)
{
    Target_RuntimeInfo_t runtime;
    const Target_Flash_t *target;
    SWD_Status_t status;
    SWD_Status_t lock_status;

    if (request_length != 0U) return USB_COMMAND_STATUS_INVALID_LENGTH;
    target = USB_CommandApp_FindLiveTarget(app, &runtime);
    if ((target == NULL) || (target->ops == NULL) ||
        (target->ops->unlock == NULL) || (target->ops->erase == NULL) ||
        (target->ops->lock == NULL))
        return USB_COMMAND_STATUS_NOT_READY;

    status = CortexM_Halt();
    if (status != SWD_STATUS_OK) return USB_COMMAND_STATUS_OPERATION_FAILED;

    status = target->ops->unlock(target->context);
    if (status != SWD_STATUS_OK) return USB_COMMAND_STATUS_OPERATION_FAILED;

    status = target->ops->erase(target->context, TARGET_FLASH_ERASE_MASS,
                                target->flash_start, target->flash_size);
    lock_status = target->ops->lock(target->context);
    if ((status != SWD_STATUS_OK) || (lock_status != SWD_STATUS_OK))
        return USB_COMMAND_STATUS_OPERATION_FAILED;

    return USB_COMMAND_STATUS_OK;
}

static USB_CommandStatus_t USB_CommandApp_ResetTarget(
    USB_CommandApp_t *app, uint16_t request_length)
{
    SWD_Status_t status;

    if (request_length != 0U) return USB_COMMAND_STATUS_INVALID_LENGTH;
    if (USB_CommandApp_EnsureSwd(app) != USB_COMMAND_STATUS_OK)
        return USB_COMMAND_STATUS_NOT_READY;

    status = CortexM_Halt();
    if (status != SWD_STATUS_OK) return USB_COMMAND_STATUS_OPERATION_FAILED;

    status = CortexM_ResetAndRun();
    app->swd_ready = 0U;
    return (status == SWD_STATUS_OK) ?
        USB_COMMAND_STATUS_OK : USB_COMMAND_STATUS_OPERATION_FAILED;
}

static USB_CommandStatus_t USB_CommandApp_TargetInfoProvider(
    void *context, USB_CommandTargetInfo_t *info)
{
    USB_CommandApp_t *app = (USB_CommandApp_t *)context;
    const Target_Flash_t *target;
    Target_RuntimeInfo_t runtime;

    if ((app == NULL) || (info == NULL))
        return USB_COMMAND_STATUS_INVALID_ARGUMENT;

    target = USB_CommandApp_FindLiveTarget(app, &runtime);
    if (target == NULL) return USB_COMMAND_STATUS_NOT_READY;

    info->vendor_id = target->vendor_id;
    info->family_id = target->family_id;
    info->algorithm_id = target->algorithm_id;
    info->runtime = runtime;
    return USB_COMMAND_STATUS_OK;
}

void USB_CommandApp_Init(
    USB_CommandApp_t *app,
    uint32_t version_major,
    uint32_t version_minor,
    uint32_t version_build,
    USB_CommandTargetInfoProvider_t target_info_provider,
    void *target_info_context)
{
    if (app == NULL) return;

    (void)memset(app, 0, sizeof(*app));
    app->version_major = version_major;
    app->version_minor = version_minor;
    app->version_build = version_build;
    app->target_info_provider = (target_info_provider != NULL) ?
        target_info_provider : USB_CommandApp_TargetInfoProvider;
    app->target_info_context = (target_info_context != NULL) ?
        target_info_context : app;
}

USB_CommandStatus_t USB_CommandApp_Dispatch(
    void *context,
    uint8_t opcode,
    const uint8_t *request,
    uint16_t request_length,
    uint8_t *response,
    uint16_t response_capacity,
    uint16_t *response_length)
{
    USB_CommandApp_t *app = (USB_CommandApp_t *)context;

    if (response_length != NULL) *response_length = 0U;
    if ((app == NULL) || (response == NULL) || (response_length == NULL) ||
        ((request == NULL) && (request_length != 0U)))
        return USB_COMMAND_STATUS_INVALID_ARGUMENT;

    switch (opcode)
    {
        case USB_COMMAND_INFO:
            return USB_CommandApp_Info(app, request_length, response,
                                       response_capacity, response_length);

        case USB_COMMAND_TARGET_INFO:
            return USB_CommandApp_TargetInfo(app, request_length, response,
                                              response_capacity, response_length);

        case USB_COMMAND_UPLOAD_BEGIN:
            return USB_CommandApp_UploadBegin(app, request, request_length);

        case USB_COMMAND_UPLOAD_DATA:
            return USB_CommandApp_UploadData(app, request, request_length);

        case USB_COMMAND_UPLOAD_END:
            return USB_CommandApp_UploadEnd(app, request_length);

        case USB_COMMAND_ERASE:
            return USB_CommandApp_Erase(app, request_length);

        case USB_COMMAND_PROGRAM:
            return USB_CommandApp_Program(app, request_length, response,
                                           response_capacity, response_length);

        case USB_COMMAND_VERIFY:
            return USB_CommandApp_Verify(app, request_length, response,
                                          response_capacity, response_length);

        case USB_COMMAND_RESET_TARGET:
            return USB_CommandApp_ResetTarget(app, request_length);

        default:
            return USB_COMMAND_STATUS_INVALID_COMMAND;
    }
}
