#include "timecore_hal.h"
#include "systemclock/systemclock.h"


/* ============================================================
 * Private Configuration
 * ============================================================ */

#define TIMECORE_TICK_FREQ_HZ       1000UL
#define TIMECORE_COUNTER_FREQ_HZ    1000000UL


/* ============================================================
 * Private Module State
 * ============================================================ */

static volatile uint32_t timecore_tick = 0U;
static volatile uint8_t  timecore_updateFlag = 0U;


/* ============================================================
 * Private Functions
 * ============================================================ */

static void TimeCore_HAL_EnableClock(void)
{
    TIMECORE_HAL_TIMER_ENABLE();
}


static void TimeCore_HAL_DisableClock(void)
{
    TIMECORE_HAL_TIMER_DISABLE();
}


static uint32_t TimeCore_HAL_GetTimerClock(void)
{
    /*
     * Current F401 clock configuration supplies an 84 MHz timer clock
     * to the supported APB1/APB2 timer peripherals.
     */
    return SystemClock_GetFrequency();
}


static void TimeCore_HAL_ConfigureTimer(void)
{
    uint32_t timer_clock = TimeCore_HAL_GetTimerClock();
    uint32_t prescaler = (timer_clock / TIMECORE_COUNTER_FREQ_HZ) - 1UL;

    TIMECORE_HAL_TIMER_INSTANCE->PSC = prescaler;
    TIMECORE_HAL_TIMER_INSTANCE->ARR =
        (TIMECORE_COUNTER_FREQ_HZ / TIMECORE_TICK_FREQ_HZ) - 1UL;
    TIMECORE_HAL_TIMER_INSTANCE->CNT = 0U;
}


static void TimeCore_HAL_ConfigureInterrupt(void)
{
    TIMECORE_HAL_TIMER_INSTANCE->EGR = TIM_EGR_UG;
    TIMECORE_HAL_TIMER_INSTANCE->SR &= ~TIM_SR_UIF;
    TIMECORE_HAL_TIMER_INSTANCE->DIER |= TIM_DIER_UIE;

    NVIC_ClearPendingIRQ(TIMECORE_HAL_TIMER_IRQn);
    NVIC_EnableIRQ(TIMECORE_HAL_TIMER_IRQn);
}


static void TimeCore_HAL_DisableInterrupt(void)
{
    NVIC_DisableIRQ(TIMECORE_HAL_TIMER_IRQn);
    NVIC_ClearPendingIRQ(TIMECORE_HAL_TIMER_IRQn);
    TIMECORE_HAL_TIMER_INSTANCE->DIER &= ~TIM_DIER_UIE;
}


/* ============================================================
 * Public Interface
 * ============================================================ */

void TimeCore_HAL_Init(void)
{
    TIMECORE_HAL_TIMER_INSTANCE->CR1 = 0U;

    TimeCore_HAL_EnableClock();
    TimeCore_HAL_ConfigureTimer();
    TimeCore_HAL_ConfigureInterrupt();

    TIMECORE_HAL_TIMER_INSTANCE->CR1 |= TIM_CR1_CEN;
}


void TimeCore_HAL_Deinit(void)
{
    TIMECORE_HAL_TIMER_INSTANCE->CR1 = 0U;
    TimeCore_HAL_DisableInterrupt();
    TimeCore_HAL_DisableClock();
}


uint32_t TimeCore_HAL_GetTick(void)
{
    return timecore_tick;
}


void TimeCore_HAL_ResetTick(void)
{
    timecore_tick = 0U;
}


void TimeCore_HAL_ClearUpdateFlag(void)
{
    timecore_updateFlag = 0U;
}


uint8_t TimeCore_HAL_GetUpdateFlag(void)
{
    return timecore_updateFlag;
}


/* ============================================================
 * Common Interrupt Handler
 * ============================================================ */

void TimeCore_HAL_IRQHandler(void)
{
    if ((TIMECORE_HAL_TIMER_INSTANCE->SR & TIM_SR_UIF) != 0U)
    {
        TIMECORE_HAL_TIMER_INSTANCE->SR &= ~TIM_SR_UIF;
        timecore_tick++;
        timecore_updateFlag = 1U;
    }
}


/* ============================================================
 * Common Interrupt Handler Test Function
 * ============================================================ */

void TimeCore_HAL_Test(void)
{
    TimeCore_HAL_Init();

    while (1)
    {
        if (TimeCore_HAL_GetUpdateFlag())
        {
            TimeCore_HAL_ClearUpdateFlag();
        }
    }
}


/* ============================================================
 * Selected Timer Interrupt Vector
 * ============================================================ */

#if (TIMECORE_HAL_TIMER == TIMECORE_HAL_TIMER_TIM1) || \
    (TIMECORE_HAL_TIMER == TIMECORE_HAL_TIMER_TIM10)

void TIM1_UP_TIM10_IRQHandler(void)
{
    TimeCore_HAL_IRQHandler();
}

#elif (TIMECORE_HAL_TIMER == TIMECORE_HAL_TIMER_TIM2)

void TIM2_IRQHandler(void)
{
    TimeCore_HAL_IRQHandler();
}

#elif (TIMECORE_HAL_TIMER == TIMECORE_HAL_TIMER_TIM3)

void TIM3_IRQHandler(void)
{
    TimeCore_HAL_IRQHandler();
}

#elif (TIMECORE_HAL_TIMER == TIMECORE_HAL_TIMER_TIM4)

void TIM4_IRQHandler(void)
{
    TimeCore_HAL_IRQHandler();
}

#elif (TIMECORE_HAL_TIMER == TIMECORE_HAL_TIMER_TIM5)

void TIM5_IRQHandler(void)
{
    TimeCore_HAL_IRQHandler();
}

#elif (TIMECORE_HAL_TIMER == TIMECORE_HAL_TIMER_TIM9)

void TIM1_BRK_TIM9_IRQHandler(void)
{
    TimeCore_HAL_IRQHandler();
}

#elif (TIMECORE_HAL_TIMER == TIMECORE_HAL_TIMER_TIM11)

void TIM1_TRG_COM_TIM11_IRQHandler(void)
{
    TimeCore_HAL_IRQHandler();
}

#endif
