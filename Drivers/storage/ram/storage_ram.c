#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "storage_ram.h"

static Storage_Status_t Storage_Ram_Read(
    void *context, uint32_t offset, uint8_t *buffer,
    uint32_t length, uint32_t *bytes_read)
{
    const Storage_RamContext_t *ram = (const Storage_RamContext_t *)context;

    if ((ram == NULL) || (buffer == NULL) || (bytes_read == NULL) ||
        (ram->data == NULL))
        return STORAGE_STATUS_INVALID_ARGUMENT;

    *bytes_read = 0U;
    (void)memcpy(buffer, &ram->data[offset], length);
    *bytes_read = length;
    return STORAGE_STATUS_OK;
}

static Storage_Status_t Storage_Ram_Write(
    void *context, uint32_t offset, const uint8_t *buffer,
    uint32_t length, uint32_t *bytes_written)
{
    Storage_RamContext_t *ram = (Storage_RamContext_t *)context;

    if ((ram == NULL) || (buffer == NULL) || (bytes_written == NULL) ||
        (ram->writable_data == NULL))
        return STORAGE_STATUS_NOT_READY;

    *bytes_written = 0U;
    (void)memcpy(&ram->writable_data[offset], buffer, length);
    *bytes_written = length;
    return STORAGE_STATUS_OK;
}

static Storage_Status_t Storage_Ram_Flush(void *context)
{
    return (context != NULL) ?
        STORAGE_STATUS_OK : STORAGE_STATUS_INVALID_ARGUMENT;
}

static Storage_Status_t Storage_Ram_InitCommon(
    Storage_t *storage, Storage_RamContext_t *context,
    const void *data, uint32_t capacity_bytes, uint8_t writable)
{
    if ((storage == NULL) || (context == NULL) ||
        ((data == NULL) && (capacity_bytes != 0U)))
        return STORAGE_STATUS_INVALID_ARGUMENT;

    context->data = (const uint8_t *)data;
    context->writable_data = (writable != 0U) ? (uint8_t *)data : NULL;

    storage->context = context;
    storage->capacity_bytes = capacity_bytes;
    storage->read = Storage_Ram_Read;
    storage->write = (writable != 0U) ? Storage_Ram_Write : NULL;
    storage->flush = (writable != 0U) ? Storage_Ram_Flush : NULL;
    return STORAGE_STATUS_OK;
}

Storage_Status_t Storage_Ram_Init(
    Storage_t *storage, Storage_RamContext_t *context,
    const void *data, uint32_t capacity_bytes)
{
    return Storage_Ram_InitCommon(storage, context, data,
                                  capacity_bytes, 0U);
}

Storage_Status_t Storage_Ram_InitWritable(
    Storage_t *storage, Storage_RamContext_t *context,
    void *data, uint32_t capacity_bytes)
{
    return Storage_Ram_InitCommon(storage, context, data,
                                  capacity_bytes, 1U);
}
