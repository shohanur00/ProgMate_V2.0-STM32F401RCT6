#include "systemclock.h"
#include "stm32f401xc.h"

#define SYSTEMCLOCK_TIMEOUT_LOOPS  (1000000UL)
#define SYSTEMCLOCK_FREQ_HZ        (84000000UL)
#define PLL_M                      (25UL)
#define PLL_N                      (336UL)
#define PLL_P_ENCODING             (1UL)  /* PLLP=01 => divide by 4 */
#define PLL_Q                      (7UL)

static uint32_t s_clock_frequency = 16000000UL;

static uint8_t SystemClock_WaitSet(volatile uint32_t *reg,
                                   uint32_t mask,
                                   uint32_t expected)
{
    uint32_t timeout = SYSTEMCLOCK_TIMEOUT_LOOPS;
    while ((*reg & mask) != expected)
    {
        if (timeout-- == 0U) return 0U;
    }
    return 1U;
}

void SystemClock_Init(void)
{
    /* Start from HSI; do not depend on a previously configured PLL. */
    s_clock_frequency = 16000000UL;
    RCC->CR |= RCC_CR_HSION;
    if (SystemClock_WaitSet(&RCC->CR, RCC_CR_HSIRDY, RCC_CR_HSIRDY) == 0U)
        return;

    RCC->CFGR &= ~RCC_CFGR_SW;
    if (SystemClock_WaitSet(&RCC->CFGR, RCC_CFGR_SWS, 0U) == 0U)
        return;

    RCC->CR &= ~RCC_CR_PLLON;
    if (SystemClock_WaitSet(&RCC->CR, RCC_CR_PLLRDY, 0U) == 0U)
        return;

    /* Enable PWR interface and select Scale 2 (84 MHz capable on F401). */
    RCC->APB1ENR |= RCC_APB1ENR_PWREN;
    (void)RCC->APB1ENR;
    PWR->CR = (PWR->CR & ~PWR_CR_VOS) | PWR_CR_VOS_1;

    /* 25 MHz crystal -> PLL input 1 MHz -> VCO 336 MHz. */
    RCC->CR |= RCC_CR_HSEON;
    if (SystemClock_WaitSet(&RCC->CR, RCC_CR_HSERDY, RCC_CR_HSERDY) == 0U)
        return;

    /* HCLK=84 MHz, PCLK1=42 MHz, PCLK2=84 MHz. */
    RCC->CFGR = (RCC->CFGR &
                 ~(RCC_CFGR_HPRE | RCC_CFGR_PPRE1 | RCC_CFGR_PPRE2)) |
                RCC_CFGR_HPRE_DIV1 | RCC_CFGR_PPRE1_DIV2 |
                RCC_CFGR_PPRE2_DIV1;

    /* Two wait states at 84 MHz; enable prefetch and both caches. */
    FLASH->ACR = (FLASH->ACR & ~FLASH_ACR_LATENCY) |
                 (2UL << FLASH_ACR_LATENCY_Pos) |
                 FLASH_ACR_PRFTEN | FLASH_ACR_ICEN | FLASH_ACR_DCEN;

    RCC->PLLCFGR = (PLL_M << RCC_PLLCFGR_PLLM_Pos) |
                   (PLL_N << RCC_PLLCFGR_PLLN_Pos) |
                   (PLL_P_ENCODING << RCC_PLLCFGR_PLLP_Pos) |
                   RCC_PLLCFGR_PLLSRC_HSE |
                   (PLL_Q << RCC_PLLCFGR_PLLQ_Pos);

    RCC->CR |= RCC_CR_PLLON;
    if (SystemClock_WaitSet(&RCC->CR, RCC_CR_PLLRDY, RCC_CR_PLLRDY) == 0U)
        return;

    RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_SW) | RCC_CFGR_SW_PLL;
    if (SystemClock_WaitSet(&RCC->CFGR, RCC_CFGR_SWS, RCC_CFGR_SWS_PLL) == 0U)
    {
        RCC->CFGR &= ~RCC_CFGR_SW; /* Fall back to HSI if PLL switch failed. */
        return;
    }

    SystemCoreClockUpdate();
    s_clock_frequency = SystemCoreClock;
}

uint8_t SystemClock_USB48_Init(void)
{
    uint32_t pll = RCC->PLLCFGR;
    if ((RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_PLL) return 0U;
    if ((pll & RCC_PLLCFGR_PLLSRC_HSE) == 0U) return 0U;
    if (((pll & RCC_PLLCFGR_PLLM) >> RCC_PLLCFGR_PLLM_Pos) != PLL_M) return 0U;
    if (((pll & RCC_PLLCFGR_PLLN) >> RCC_PLLCFGR_PLLN_Pos) != PLL_N) return 0U;
    if (((pll & RCC_PLLCFGR_PLLQ) >> RCC_PLLCFGR_PLLQ_Pos) != PLL_Q) return 0U;
    return 1U; /* PLLQ = 336 MHz / 7 = 48 MHz for USB OTG FS. */
}

uint32_t SystemClock_GetFrequency(void)
{
    return s_clock_frequency;
}
