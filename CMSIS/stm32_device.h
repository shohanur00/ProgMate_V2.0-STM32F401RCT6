#ifndef STM32_DEVICE_H
#define STM32_DEVICE_H

/*
 * Project-level device selector.
 * MCU_FAMILY_STM32F401 is set only by the STM32F401RCT6 build.
 */
#if defined(MCU_FAMILY_STM32F401)
#ifndef STM32F401xC
#define STM32F401xC
#endif
#include "stm32f401xc.h"
#elif defined(MCU_FAMILY_STM32G431)
#include "stm32g431xx.h"
#else
#error "Unsupported or undefined MCU family"
#endif

#endif /* STM32_DEVICE_H */
