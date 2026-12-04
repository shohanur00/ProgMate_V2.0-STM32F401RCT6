/**
 * @file swd_timer.c
 * @brief F401 SWD timer service using TIM5 (32-bit APB1 timer).
 */
#include "swd_timer.h"

#include "stm32_device.h"
#include "systemclock/systemclock.h"

#define SWD_TIMER_MAX_PRESCALER 65536UL
#define SWD_TIMER_MAX_PERIOD    65536UL

static volatile bool s_running = false;
static SWD_TimerCallback_t s_callback = (SWD_TimerCallback_t)0;

bool SWD_Timer_Init(uint32_t tick_hz)
{
    uint32_t timer_input_hz;
    uint32_t prescaler;
    uint32_t counter_hz;
    uint32_t period;

    /*
     * F401 clock tree: SYSCLK=84 MHz, APB1=42 MHz, APB1 timer clock=84 MHz.
     * TIM5 is kept separate from TimeCore's TIM2.
     */
    timer_input_hz = SystemClock_GetFrequency();
    if ((tick_hz == 0U) || (timer_input_hz == 0U) ||
        (tick_hz > timer_input_hz))
        return false;

    RCC->APB1ENR |= RCC_APB1ENR_TIM5EN;
    (void)RCC->APB1ENR;

    TIM5->CR1 = 0U;
    TIM5->DIER = 0U;
    TIM5->PSC = 0U;
    TIM5->ARR = 0xFFFFFFFFUL;
    TIM5->CNT = 0U;
    TIM5->SR = 0U;

    prescaler = timer_input_hz / tick_hz;
    if (prescaler == 0U) return false;
    if (prescaler > SWD_TIMER_MAX_PRESCALER)
        prescaler = SWD_TIMER_MAX_PRESCALER;

    counter_hz = timer_input_hz / prescaler;
    period = counter_hz / tick_hz;
    if ((period == 0U) || (period > SWD_TIMER_MAX_PERIOD))
        return false;

    TIM5->PSC = prescaler - 1U;
    TIM5->ARR = period - 1U;
    TIM5->CNT = 0U;
    TIM5->EGR = TIM_EGR_UG;
    TIM5->SR = 0U;
    TIM5->DIER = TIM_DIER_UIE;

    NVIC_ClearPendingIRQ(TIM5_IRQn);
    NVIC_SetPriority(TIM5_IRQn, 6U);
    NVIC_EnableIRQ(TIM5_IRQn);

    s_running = false;
    return true;
}

bool SWD_Timer_Start(void)
{
    if ((TIM5->DIER & TIM_DIER_UIE) == 0U) return false;
    TIM5->CNT = 0U;
    TIM5->SR = 0U;
    NVIC_ClearPendingIRQ(TIM5_IRQn);
    s_running = true;
    TIM5->CR1 |= TIM_CR1_CEN;
    return true;
}

void SWD_Timer_Stop(void)
{
    TIM5->CR1 &= ~TIM_CR1_CEN;
    s_running = false;
}

bool SWD_Timer_IsRunning(void)
{
    return s_running;
}

void SWD_Timer_SetCallback(SWD_TimerCallback_t callback)
{
    s_callback = callback;
}

void SWD_Timer_IRQHandler(void)
{
    if ((TIM5->SR & TIM_SR_UIF) == 0U) return;
    TIM5->SR = (uint32_t)~TIM_SR_UIF;
    if (s_running && (s_callback != (SWD_TimerCallback_t)0))
        s_callback();
}

void TIM5_IRQHandler(void)
{
    SWD_Timer_IRQHandler();
}
