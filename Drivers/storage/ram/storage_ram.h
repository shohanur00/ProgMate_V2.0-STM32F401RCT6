#ifndef STORAGE_RAM_H
#define STORAGE_RAM_H

#include <stdint.h>
#include "../storage.h"

/**
 * @file storage_ram.h
 * @brief RAM adapter. Init() is read-only; InitWritable() enables writes.
 */

typedef struct
{
    const uint8_t *data;
    uint8_t *writable_data;
} Storage_RamContext_t;

/**
 * Initialize a read-only view over RAM or memory-mapped flash.
 * The adapter does not copy or own the supplied memory.
 */
Storage_Status_t Storage_Ram_Init(
    Storage_t *storage, Storage_RamContext_t *context,
    const void *data, uint32_t capacity_bytes);

/** Initialize a writable RAM-backed storage view. */
Storage_Status_t Storage_Ram_InitWritable(
    Storage_t *storage, Storage_RamContext_t *context,
    void *data, uint32_t capacity_bytes);

#endif /* STORAGE_RAM_H */
