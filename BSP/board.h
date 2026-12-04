#ifndef BOARD_H
#define BOARD_H


#if defined(MCU_FAMILY_STM32F401)
    #if BOOTLOADER == 1U
        #include "board_f401_bootloader.h"
    #else
        #include "board_f401_firmware.h"
    #endif
#elif defined(MCU_FAMILY_STM32G431)
    #if BOOTLOADER == 1U
        #include "board_bootloader.h"
    #else
        #include "board_firmware.h"
    #endif
#else
    #error "Unsupported board MCU family"
#endif

/* ============================================================================
 * Board Information
 * ========================================================================== */

#define BOARD_NAME                  "STM32F401RCT6"
#define BOARD_VERSION               "1.0"


#endif /* BOARD_H */