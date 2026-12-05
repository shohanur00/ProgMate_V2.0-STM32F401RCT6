#ifndef BOARD_H
#define BOARD_H

#if BOOTLOADER == 1U
    #include "board_f401_bootloader.h"
#else
    #include "board_f401_firmware.h"
#endif

#define BOARD_NAME "STM32F401RCT6 Black Pill"
#define BOARD_VERSION "2.0"

#endif /* BOARD_H */
