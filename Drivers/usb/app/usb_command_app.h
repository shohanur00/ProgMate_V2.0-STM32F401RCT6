#ifndef USB_COMMAND_APP_H
#define USB_COMMAND_APP_H

#include <stdint.h>
#include "usb_command.h"
#include "../../target/target_flash.h"
#include "../../target/package/target_package_reader.h"
#include "../../storage/storage.h"
#include "../../storage/ram/storage_ram.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Target identity returned by the board/SWD integration layer.
 * The provider must populate this only after a successful live identity read.
 */
typedef struct
{
    uint16_t vendor_id;
    uint16_t family_id;
    uint16_t algorithm_id;
    Target_RuntimeInfo_t runtime;
} USB_CommandTargetInfo_t;

typedef USB_CommandStatus_t (*USB_CommandTargetInfoProvider_t)(
    void *context, USB_CommandTargetInfo_t *info);

#define USB_COMMAND_APP_UPLOAD_CAPACITY (40UL * 1024UL)

typedef struct
{
    uint32_t version_major;
    uint32_t version_minor;
    uint32_t version_build;
    USB_CommandTargetInfoProvider_t target_info_provider;
    void *target_info_context;
    Storage_t upload_storage;
    Storage_RamContext_t upload_ram_context;
    Target_PackageReader_t package_reader;
    uint32_t upload_size;
    uint32_t upload_received;
    uint8_t upload_ready;
    uint8_t swd_ready;
} USB_CommandApp_t;

/* Initializes immutable application metadata and optional live target provider. */
void USB_CommandApp_Init(
    USB_CommandApp_t *app,
    uint32_t version_major,
    uint32_t version_minor,
    uint32_t version_build,
    USB_CommandTargetInfoProvider_t target_info_provider,
    void *target_info_context);

/* Dispatch callback compatible with USB_CommandDispatch_t. */
USB_CommandStatus_t USB_CommandApp_Dispatch(
    void *context,
    uint8_t opcode,
    const uint8_t *request,
    uint16_t request_length,
    uint8_t *response,
    uint16_t response_capacity,
    uint16_t *response_length);

#ifdef __cplusplus
}
#endif
#endif /* USB_COMMAND_APP_H */
