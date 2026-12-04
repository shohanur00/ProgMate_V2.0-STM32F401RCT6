#ifndef BL_FLASH_CONFIG_H
#define BL_FLASH_CONFIG_H

/* STM32F401RCT6: 256 KiB Flash, sectors 0..5. */
#define BL_FLASH_START_ADDRESS          (0x08000000UL)
#define BL_FLASH_SIZE                   (256UL * 1024UL)
#define BL_FLASH_END_ADDRESS            (BL_FLASH_START_ADDRESS + BL_FLASH_SIZE - 1UL)

/* Sector 0: 16 KiB bootloader. */
#define BL_BOOTLOADER_START_ADDRESS     (0x08000000UL)
#define BL_BOOTLOADER_SIZE              (16UL * 1024UL)
#define BL_BOOTLOADER_END_ADDRESS       (BL_BOOTLOADER_START_ADDRESS + BL_BOOTLOADER_SIZE - 1UL)

/*
 * Application occupies sectors 1..4:
 * 0x08004000..0x0801FFFF = 112 KiB.
 * Sector 4 is 64 KiB and must be erased as a whole.
 */
#define BL_APP_START_ADDRESS            (0x08004000UL)
#define BL_APP_SIZE                     (112UL * 1024UL)
#define BL_APP_END_ADDRESS              (BL_APP_START_ADDRESS + BL_APP_SIZE - 1UL)

/* Metadata exclusively owns sector 5 (128 KiB). */
#define BL_METADATA_START_ADDRESS       (0x08020000UL)
#define BL_METADATA_SIZE                (128UL * 1024UL)
#define BL_METADATA_END_ADDRESS         (BL_METADATA_START_ADDRESS + BL_METADATA_SIZE - 1UL)

#define BL_FIRMWARE_METADATA_MAGIC      (0x424C4D44UL)
#define BL_UPDATE_STATUS_INVALID        (0x00000000UL)
#define BL_UPDATE_STATUS_VALID          (0xA5A5A5A5UL)

/* Sector-based Flash has no independent 2 KiB application-data erase region. */
/* Application data must use external storage or a future append-only sector layout. */

#define BL_FLASH_CRC16_POLYNOMIAL       (0x1021U)
#define BL_FLASH_CRC16_INITIAL          (0xFFFFU)

#endif /* BL_FLASH_CONFIG_H */
