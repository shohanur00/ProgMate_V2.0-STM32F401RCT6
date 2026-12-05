#include <stddef.h>
#include <stdint.h>

#include "storage.h"

static Storage_Status_t Storage_CheckRange(
    const Storage_t *storage, uint32_t offset, uint32_t length)
{
    if (storage == NULL)
        return STORAGE_STATUS_INVALID_ARGUMENT;

    /* Subtraction-based check avoids offset + length overflow. */
    if ((offset > storage->capacity_bytes) ||
        (length > (storage->capacity_bytes - offset)))
        return STORAGE_STATUS_OUT_OF_RANGE;

    return STORAGE_STATUS_OK;
}

Storage_Status_t Storage_ReadExact(
    const Storage_t *storage,
    uint32_t offset,
    uint8_t *buffer,
    uint32_t length)
{
    uint32_t bytes_read = 0U;
    Storage_Status_t status;

    if (length == 0U)
        return STORAGE_STATUS_OK;

    if ((storage == NULL) || (buffer == NULL) ||
        (storage->context == NULL) || (storage->read == NULL))
        return STORAGE_STATUS_INVALID_ARGUMENT;

    status = Storage_CheckRange(storage, offset, length);
    if (status != STORAGE_STATUS_OK)
        return status;

    status = storage->read(storage->context, offset, buffer, length,
                           &bytes_read);
    if (status != STORAGE_STATUS_OK)
        return status;

    return (bytes_read == length) ?
        STORAGE_STATUS_OK : STORAGE_STATUS_SHORT_READ;
}

Storage_Status_t Storage_WriteExact(
    const Storage_t *storage,
    uint32_t offset,
    const uint8_t *buffer,
    uint32_t length)
{
    uint32_t bytes_written = 0U;
    Storage_Status_t status;

    if (length == 0U)
        return STORAGE_STATUS_OK;

    if ((storage == NULL) || (buffer == NULL) ||
        (storage->context == NULL))
        return STORAGE_STATUS_INVALID_ARGUMENT;

    if (storage->write == NULL)
        return STORAGE_STATUS_NOT_READY;

    status = Storage_CheckRange(storage, offset, length);
    if (status != STORAGE_STATUS_OK)
        return status;

    status = storage->write(storage->context, offset, buffer, length,
                            &bytes_written);
    if (status != STORAGE_STATUS_OK)
        return status;

    return (bytes_written == length) ?
        STORAGE_STATUS_OK : STORAGE_STATUS_SHORT_WRITE;
}

Storage_Status_t Storage_Flush(const Storage_t *storage)
{
    if ((storage == NULL) || (storage->context == NULL))
        return STORAGE_STATUS_INVALID_ARGUMENT;

    if (storage->flush == NULL)
        return STORAGE_STATUS_OK;

    return storage->flush(storage->context);
}
