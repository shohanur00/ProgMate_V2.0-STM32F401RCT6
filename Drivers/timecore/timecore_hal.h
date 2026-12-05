/**
 * @file timecore_hal.h
 * @brief STM32F401 TIM2 hardware abstraction for TimeCore.
 */

#ifndef TIMECORE_HAL_H
#define TIMECORE_HAL_H

#include <stdint.h>
#include "stm32_device.h"

/* The F401 port uses TIM2 as the 1 ms TimeCore time base. */
#define TIMECORE_HAL_TIMER_TIM2 2U
#define TIMECORE_HAL_TIMER TIMECORE_HAL_TIMER_TIM2

#define TIMECORE_HAL_TIMER_INSTANCE TIM2
#define TIMECORE_HAL_TIMER_IRQn TIM2_IRQn
#define TIMECORE_HAL_TIMER_ENABLE()  (RCC->APB1ENR |= RCC_APB1ENR_TIM2EN)
#define TIMECORE_HAL_TIMER_DISABLE() (RCC->APB1ENR &= ~RCC_APB1ENR_TIM2EN)

/* HAL Interface */
void TimeCore_HAL_Init(void);
void TimeCore_HAL_Deinit(void);
uint32_t TimeCore_HAL_GetTick(void);
void TimeCore_HAL_ResetTick(void);
void TimeCore_HAL_ClearUpdateFlag(void);
uint8_t TimeCore_HAL_GetUpdateFlag(void);
void TimeCore_HAL_IRQHandler(void);
void TimeCore_HAL_Test(void);

#endif /* TIMECORE_HAL_H */
