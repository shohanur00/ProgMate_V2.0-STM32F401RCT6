#include "systemclock.h"

#include "stm32_device.h"
#include "system_stm32f4xx.h"

#define F401_HSE_VALUE_HZ          25000000UL
#define F401_HSI_VALUE_HZ          16000000UL
#define F401_SYSCLK_VALUE_HZ       84000000UL
#define F401_PLL_M_HSE             25UL
#define F401_PLL_M_HSI             16UL
#define F401_PLL_N                 336UL
#define F401_PLL_P_BITS            1UL /* PLLP encoding 01 = divide by 4 */
#define F401_PLL_Q                 7UL
#define F401_CLOCK_TIMEOUT         1000000UL

static uint32_t systemclock_frequency_hz = F401_HSI_VALUE_HZ;

static uint8_t F401_WaitForFlag(volatile uint32_t *reg,
                                uint32_t mask,
                                uint8_t set)
{
    uint32_t timeout = F401_CLOCK_TIMEOUT;

    while (((*reg & mask) != 0U) != (set != 0U))
    {
        if (timeout-- == 0U)
        {
            return 0U;
        }
    }

    return 1U;
}

static uint8_t F401_SelectHSIAndStopPLL(void)
{
    if ((RCC->CFGR & RCC_CFGR_SWS) != 0U)
    {
        RCC->CR |= RCC_CR_HSION;
        if (F401_WaitForFlag(&RCC->CR, RCC_CR_HSIRDY, 1U) == 0U)
            return 0U;

        RCC->CFGR &= ~RCC_CFGR_SW;
        if (F401_WaitForFlag(&RCC->CFGR, RCC_CFGR_SWS, 0U) == 0U)
            return 0U;
    }

    RCC->CR &= ~RCC_CR_PLLON;
    return F401_WaitForFlag(&RCC->CR, RCC_CR_PLLRDY, 0U);
}

static uint8_t F401_StartPLL(uint8_t use_hse)
{
    uint32_t pll_m = (use_hse != 0U) ? F401_PLL_M_HSE : F401_PLL_M_HSI;

    /*
     * MAIN is entered from the bootloader with PLL potentially still selected
     * as SYSCLK. The helper first selects HSI, then stops the old PLL.
     */
    if (F401_SelectHSIAndStopPLL() == 0U)
        return 0U;

    RCC->PLLCFGR =
        (pll_m << RCC_PLLCFGR_PLLM_Pos) |
        (F401_PLL_N << RCC_PLLCFGR_PLLN_Pos) |
        (F401_PLL_P_BITS << RCC_PLLCFGR_PLLP_Pos) |
        ((use_hse != 0U) ? RCC_PLLCFGR_PLLSRC_HSE : RCC_PLLCFGR_PLLSRC_HSI) |
        (F401_PLL_Q << RCC_PLLCFGR_PLLQ_Pos);

    RCC->CR |= RCC_CR_PLLON;
    return F401_WaitForFlag(&RCC->CR, RCC_CR_PLLRDY, 1U);
}

void SystemClock_Init(void)
{
    uint8_t use_hse = 0U;
    uint8_t pll_ready;

    /* Enable PWR interface and select voltage scale 2 (the F401 84 MHz operating range). */
    RCC->APB1ENR |= RCC_APB1ENR_PWREN;
    (void)RCC->APB1ENR;

    /* VOS can only be changed while PLL is off; MAIN may be entered from PLL. */
    if (F401_SelectHSIAndStopPLL() == 0U)
    {
        SystemCoreClockUpdate();
        systemclock_frequency_hz = SystemCoreClock;
        return;
    }

    PWR->CR = (PWR->CR & ~PWR_CR_VOS) | PWR_CR_VOS_1;
    if (F401_WaitForFlag(&PWR->CSR, PWR_CSR_VOSRDY, 1U) == 0U)
    {
        SystemCoreClockUpdate();
        systemclock_frequency_hz = SystemCoreClock;
        return;
    }

    /* Two Flash wait states are required for 84 MHz operation. */
    FLASH->ACR = FLASH_ACR_ICEN | FLASH_ACR_DCEN |
                 FLASH_ACR_PRFTEN | FLASH_ACR_LATENCY_2WS;

    /* A 25 MHz crystal is used in crystal mode (HSEBYP remains cleared). */
    RCC->CR &= ~RCC_CR_HSEBYP;
    RCC->CR |= RCC_CR_HSEON;
    if (F401_WaitForFlag(&RCC->CR, RCC_CR_HSERDY, 1U) != 0U)
    {
        use_hse = 1U;
    }

    /* HSE 25 MHz / 25 and HSI 16 MHz / 16 both feed a 1 MHz PLL input. */
    pll_ready = F401_StartPLL(use_hse);
    if ((pll_ready == 0U) && (use_hse != 0U))
    {
        /* If the external crystal/PLL path fails, retry from the internal HSI. */
        use_hse = 0U;
        pll_ready = F401_StartPLL(use_hse);
    }

    if (pll_ready != 0U)
    {
        /* APB1 = 42 MHz, APB2 = 84 MHz, AHB = 84 MHz. */
        RCC->CFGR = (RCC->CFGR &
                    ~(RCC_CFGR_HPRE | RCC_CFGR_PPRE1 | RCC_CFGR_PPRE2)) |
                    RCC_CFGR_PPRE1_DIV2;

        RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_SW) | RCC_CFGR_SW_PLL;

        {
            uint32_t timeout = F401_CLOCK_TIMEOUT;
            while ((RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_PLL)
            {
                if (timeout-- == 0U)
                {
                    break;
                }
            }

        }
    }

    SystemCoreClockUpdate();
    systemclock_frequency_hz = SystemCoreClock;
}

uint8_t SystemClock_USB48_Init(void)
{
    uint32_t pll = RCC->PLLCFGR;
    uint32_t pll_m = (pll & RCC_PLLCFGR_PLLM) >> RCC_PLLCFGR_PLLM_Pos;
    uint32_t pll_n = (pll & RCC_PLLCFGR_PLLN) >> RCC_PLLCFGR_PLLN_Pos;
    uint32_t pll_p = (pll & RCC_PLLCFGR_PLLP) >> RCC_PLLCFGR_PLLP_Pos;
    uint32_t pll_q = (pll & RCC_PLLCFGR_PLLQ) >> RCC_PLLCFGR_PLLQ_Pos;

    /*
     * USB FS requires an accurate 48 MHz clock. Accept only the verified
     * HSE=25 MHz, M=25, N=336, P=4, Q=7 configuration.
     * The HSI fallback is deliberately rejected for USB.
     */
    if (((RCC->CR & (RCC_CR_PLLRDY | RCC_CR_HSERDY)) !=
         (RCC_CR_PLLRDY | RCC_CR_HSERDY)) ||
        ((pll & RCC_PLLCFGR_PLLSRC) == 0U) ||
        (pll_m != F401_PLL_M_HSE) ||
        (pll_n != F401_PLL_N) ||
        (pll_p != F401_PLL_P_BITS) ||
        (pll_q != F401_PLL_Q) ||
        (systemclock_frequency_hz != F401_SYSCLK_VALUE_HZ))
    {
        return 0U;
    }

    return 1U;
}

uint32_t SystemClock_GetFrequency(void)
{
    return systemclock_frequency_hz;
}
