/**
 * @file timecore_hal.h
 * @brief Hardware Abstraction Layer for TimeCore module on STM32F401.
 * @details Select any general-purpose or advanced timer available on
 *          STM32F401xC/xD devices.
 */

#ifndef TIMECORE_HAL_H
#define TIMECORE_HAL_H

#include <stdint.h>
#include "stm32_device.h"

/* ============================================================
 * TimeCore Timer Selection
 * ============================================================ */

#define TIMECORE_HAL_TIMER_TIM1       1U
#define TIMECORE_HAL_TIMER_TIM2       2U
#define TIMECORE_HAL_TIMER_TIM3       3U
#define TIMECORE_HAL_TIMER_TIM4       4U
#define TIMECORE_HAL_TIMER_TIM5       5U
#define TIMECORE_HAL_TIMER_TIM9       9U
#define TIMECORE_HAL_TIMER_TIM10     10U
#define TIMECORE_HAL_TIMER_TIM11     11U

/* ============================================================
 * Selected Timer
 * ============================================================ */

/* Change this macro to select the TimeCore hardware timer. */
#define TIMECORE_HAL_TIMER            TIMECORE_HAL_TIMER_TIM2

/* ============================================================
 * Timer Hardware Mapping
 * ============================================================ */

#if (TIMECORE_HAL_TIMER == TIMECORE_HAL_TIMER_TIM1)

    #define TIMECORE_HAL_TIMER_INSTANCE    TIM1
    #define TIMECORE_HAL_TIMER_IRQn        TIM1_UP_TIM10_IRQn
    #define TIMECORE_HAL_TIMER_ENABLE()    (RCC->APB2ENR |= RCC_APB2ENR_TIM1EN)
    #define TIMECORE_HAL_TIMER_DISABLE()   (RCC->APB2ENR &= ~RCC_APB2ENR_TIM1EN)

#elif (TIMECORE_HAL_TIMER == TIMECORE_HAL_TIMER_TIM2)

    #define TIMECORE_HAL_TIMER_INSTANCE    TIM2
    #define TIMECORE_HAL_TIMER_IRQn        TIM2_IRQn
    #define TIMECORE_HAL_TIMER_ENABLE()    (RCC->APB1ENR |= RCC_APB1ENR_TIM2EN)
    #define TIMECORE_HAL_TIMER_DISABLE()   (RCC->APB1ENR &= ~RCC_APB1ENR_TIM2EN)

#elif (TIMECORE_HAL_TIMER == TIMECORE_HAL_TIMER_TIM3)

    #define TIMECORE_HAL_TIMER_INSTANCE    TIM3
    #define TIMECORE_HAL_TIMER_IRQn        TIM3_IRQn
    #define TIMECORE_HAL_TIMER_ENABLE()    (RCC->APB1ENR |= RCC_APB1ENR_TIM3EN)
    #define TIMECORE_HAL_TIMER_DISABLE()   (RCC->APB1ENR &= ~RCC_APB1ENR_TIM3EN)

#elif (TIMECORE_HAL_TIMER == TIMECORE_HAL_TIMER_TIM4)

    #define TIMECORE_HAL_TIMER_INSTANCE    TIM4
    #define TIMECORE_HAL_TIMER_IRQn        TIM4_IRQn
    #define TIMECORE_HAL_TIMER_ENABLE()    (RCC->APB1ENR |= RCC_APB1ENR_TIM4EN)
    #define TIMECORE_HAL_TIMER_DISABLE()   (RCC->APB1ENR &= ~RCC_APB1ENR_TIM4EN)

#elif (TIMECORE_HAL_TIMER == TIMECORE_HAL_TIMER_TIM5)

    #define TIMECORE_HAL_TIMER_INSTANCE    TIM5
    #define TIMECORE_HAL_TIMER_IRQn        TIM5_IRQn
    #define TIMECORE_HAL_TIMER_ENABLE()    (RCC->APB1ENR |= RCC_APB1ENR_TIM5EN)
    #define TIMECORE_HAL_TIMER_DISABLE()   (RCC->APB1ENR &= ~RCC_APB1ENR_TIM5EN)

#elif (TIMECORE_HAL_TIMER == TIMECORE_HAL_TIMER_TIM9)

    #define TIMECORE_HAL_TIMER_INSTANCE    TIM9
    #define TIMECORE_HAL_TIMER_IRQn        TIM1_BRK_TIM9_IRQn
    #define TIMECORE_HAL_TIMER_ENABLE()    (RCC->APB2ENR |= RCC_APB2ENR_TIM9EN)
    #define TIMECORE_HAL_TIMER_DISABLE()   (RCC->APB2ENR &= ~RCC_APB2ENR_TIM9EN)

#elif (TIMECORE_HAL_TIMER == TIMECORE_HAL_TIMER_TIM10)

    #define TIMECORE_HAL_TIMER_INSTANCE    TIM10
    #define TIMECORE_HAL_TIMER_IRQn        TIM1_UP_TIM10_IRQn
    #define TIMECORE_HAL_TIMER_ENABLE()    (RCC->APB2ENR |= RCC_APB2ENR_TIM10EN)
    #define TIMECORE_HAL_TIMER_DISABLE()   (RCC->APB2ENR &= ~RCC_APB2ENR_TIM10EN)

#elif (TIMECORE_HAL_TIMER == TIMECORE_HAL_TIMER_TIM11)

    #define TIMECORE_HAL_TIMER_INSTANCE    TIM11
    #define TIMECORE_HAL_TIMER_IRQn        TIM1_TRG_COM_TIM11_IRQn
    #define TIMECORE_HAL_TIMER_ENABLE()    (RCC->APB2ENR |= RCC_APB2ENR_TIM11EN)
    #define TIMECORE_HAL_TIMER_DISABLE()   (RCC->APB2ENR &= ~RCC_APB2ENR_TIM11EN)

#else

    #error "Unsupported timer selected for STM32F401 TimeCore HAL"

#endif

/* ============================================================
 * HAL Interface
 * ============================================================ */

void TimeCore_HAL_Init(void);
void TimeCore_HAL_Deinit(void);
uint32_t TimeCore_HAL_GetTick(void);
void TimeCore_HAL_ResetTick(void);
void TimeCore_HAL_ClearUpdateFlag(void);
uint8_t TimeCore_HAL_GetUpdateFlag(void);
void TimeCore_HAL_IRQHandler(void);
void TimeCore_HAL_Test(void);

#endif /* TIMECORE_HAL_H */
