# STM32F401RCT6 Internal Flash Layout

## Status

**Proposed port layout; not yet enabled in the bootloader or hardware-validated.**

The source bootloader assumes uniform 2 KiB erase pages. That assumption is not valid on STM32F401RCT6. The F401 flash controller erases sectors with non-uniform sizes, so the G431 flash implementation must not be reused.

## F401xC flash geometry

The STM32F401xC device has 256 KiB of internal Flash:

| Sector | Start | Size | End (inclusive) |
|---:|---:|---:|---:|
| 0 | 0x08000000 | 16 KiB | 0x08003FFF |
| 1 | 0x08004000 | 16 KiB | 0x08007FFF |
| 2 | 0x08008000 | 16 KiB | 0x0800BFFF |
| 3 | 0x0800C000 | 16 KiB | 0x0800FFFF |
| 4 | 0x08010000 | 64 KiB | 0x0801FFFF |
| 5 | 0x08020000 | 128 KiB | 0x0803FFFF |

## Proposed partition

| Region | Start | Reserved size | Sector ownership |
|---|---:|---:|---|
| Bootloader | 0x08000000 | 16 KiB | Sector 0 |
| Main application | 0x08004000 | 112 KiB | Sectors 1–4 |
| Boot metadata | 0x08020000 | 128 KiB | Sector 5 |

This layout keeps every independently erased region on whole-sector boundaries:

- Updating the application may erase sectors 1–4 only.
- Saving boot metadata may erase sector 5 only.
- The bootloader sector 0 is never included in either operation.
- The metadata sector is deliberately not shared with application data.

The legacy `BL_APP_DATA_START_ADDRESS` / `BL_APP_DATA_SIZE` definitions describe a 2 KiB region in the G431 layout. Code search of the audited source found no consumer of those definitions outside the configuration/documentation. They must not be carried forward as an independently erasable F401 region. If persistent application data is needed later, reserve a separate sector or design a wear-levelled journal with explicit power-fail semantics.

## Build memory regions

- `BOOTLOADER`: Flash origin 0x08000000, length 16 KiB.
- `MAIN`: Flash origin 0x08004000, length 112 KiB.
- `FULL`: standalone firmware may use all 256 KiB from 0x08000000 when the bootloader/metadata partition is not present.

## Required implementation changes

1. Replace the G431 page-number erase algorithm with F401 sector-number selection (SER/SNB/STRT).
2. Use the F401 Flash status/error flags and clear semantics.
3. Use F401-supported programming parallelism/alignment; do not reuse G431 double-word programming.
4. Make metadata erase operate on sector 5 as a whole.
5. Reject all application writes/erases outside sectors 1–4.
6. Add host tests for every sector boundary, range overflow, metadata isolation, and sector selection.
7. Verify the final linker map for BOOTLOADER, MAIN, and FULL builds.

## Safety gate

Until the F401 flash driver, linker regions, and host tests are complete, do not flash an F401 bootloader image or run firmware update/erase operations on the board. In particular, a 2 KiB erase request must never be translated into a guessed F401 sector number.
