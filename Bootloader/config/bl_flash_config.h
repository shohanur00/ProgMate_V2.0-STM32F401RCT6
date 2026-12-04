#ifndef BL_FLASH_CONFIG_H
#define BL_FLASH_CONFIG_H

/* STM32F401RCT6: 256 KiB Flash, six physical sectors. */
#define BL_FLASH_START_ADDRESS          (0x08000000UL)
#define BL_FLASH_SIZE                   (256UL * 1024UL)
#define BL_FLASH_END_ADDRESS            (BL_FLASH_START_ADDRESS + BL_FLASH_SIZE - 1UL)

/* Sector 0: 16 KiB bootloader. */
#define BL_BOOTLOADER_START_ADDRESS     (0x08000000UL)
#define BL_BOOTLOADER_SIZE              (16UL * 1024UL)
#define BL_BOOTLOADER_END_ADDRESS       (BL_BOOTLOADER_START_ADDRESS + BL_BOOTLOADER_SIZE - 1UL)

/*
 * Sectors 1-4: 16 KiB + 16 KiB + 16 KiB + 64 KiB = 112 KiB.
 * The application occupies complete erase sectors only.
 */
#define BL_APP_START_ADDRESS            (0x08004000UL)
#define BL_APP_SIZE                     (112UL * 1024UL)
#define BL_APP_END_ADDRESS              (BL_APP_START_ADDRESS + BL_APP_SIZE - 1UL)

/*
 * Sector 5 is reserved exclusively for boot metadata.
 * STM32F401 sector erase is 128 KiB; metadata cannot be erased independently
 * from another logical region in this sector.
 */
#define BL_METADATA_START_ADDRESS       (0x08020000UL)
#define BL_METADATA_SIZE                (128UL * 1024UL)
#define BL_METADATA_END_ADDRESS         (BL_METADATA_START_ADDRESS + BL_METADATA_SIZE - 1UL)

#define BL_FIRMWARE_METADATA_MAGIC      (0x424C4D44UL)
#define BL_UPDATE_STATUS_INVALID        (0x00000000UL)
#define BL_UPDATE_STATUS_VALID          (0xA5A5A5A5UL)

/* Physical sector numbers in the STM32F401RCT6 Flash controller. */
#define BL_FLASH_SECTOR_BOOTLOADER      0U
#define BL_FLASH_SECTOR_APP_FIRST       1U
#define BL_FLASH_SECTOR_APP_LAST        4U
#define BL_FLASH_SECTOR_METADATA        5U

#define BL_FLASH_CRC16_POLYNOMIAL       (0x1021U)
#define BL_FLASH_CRC16_INITIAL          (0xFFFFU)

#endif /* BL_FLASH_CONFIG_H */
