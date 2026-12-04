#ifndef BOARD_H
#define BOARD_H

#if defined(MCU_FAMILY_STM32F401)
    #if BOOTLOADER == 1U
        #include "board_f401_bootloader.h"
    #else
        #include "board_f401_firmware.h"
    #endif
    #define BOARD_NAME "STM32F401RCT6 Black Pill"
#else
    #if BOOTLOADER == 1U
        #include "board_bootloader.h"
    #else
        #include "board_firmware.h"
    #endif
    #define BOARD_NAME "STM32G431CBT6"
#endif

#define BOARD_VERSION "2.0"

#endif /* BOARD_H */
