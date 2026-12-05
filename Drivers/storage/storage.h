#ifndef STORAGE_H
#define STORAGE_H

#include <stdint.h>

/**
 * @file storage.h
 * @brief Byte-addressable storage interface with optional write support.
 *
 * Read-only backends leave write/flush callbacks NULL. Writable backends must
 * report the exact number of bytes transferred by each operation.
 */

typedef enum
{
    STORAGE_STATUS_OK = 0,
    STORAGE_STATUS_INVALID_ARGUMENT,
    STORAGE_STATUS_OUT_OF_RANGE,
    STORAGE_STATUS_IO_ERROR,
    STORAGE_STATUS_SHORT_READ,
    STORAGE_STATUS_SHORT_WRITE,
    STORAGE_STATUS_NOT_READY
} Storage_Status_t;

typedef Storage_Status_t (*Storage_ReadFn)(
    void *context, uint32_t offset, uint8_t *buffer,
    uint32_t length, uint32_t *bytes_read);

typedef Storage_Status_t (*Storage_WriteFn)(
    void *context, uint32_t offset, const uint8_t *buffer,
    uint32_t length, uint32_t *bytes_written);

typedef Storage_Status_t (*Storage_FlushFn)(void *context);

typedef struct
{
    void *context;
    uint32_t capacity_bytes;
    Storage_ReadFn read;
    Storage_WriteFn write;
    Storage_FlushFn flush;
} Storage_t;

/** Read exactly length bytes after checking storage bounds. */
Storage_Status_t Storage_ReadExact(
    const Storage_t *storage, uint32_t offset,
    uint8_t *buffer, uint32_t length);

/** Write exactly length bytes; read-only backends return NOT_READY. */
Storage_Status_t Storage_WriteExact(
    const Storage_t *storage, uint32_t offset,
    const uint8_t *buffer, uint32_t length);

/** Commit pending backend writes. A missing flush callback is a no-op. */
Storage_Status_t Storage_Flush(const Storage_t *storage);

#endif /* STORAGE_H */
