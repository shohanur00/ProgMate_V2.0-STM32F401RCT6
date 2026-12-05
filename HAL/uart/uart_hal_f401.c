#include "uart_hal.h"
#include <stddef.h>
#include "systemclock/systemclock.h"

static uint32_t UART_F401_GetPCLK1(void)
{
    uint32_t frequency = SystemClock_GetFrequency();
    uint32_t prescaler = (RCC->CFGR & RCC_CFGR_PPRE1) >> RCC_CFGR_PPRE1_Pos;

    if (prescaler < 4U)
    {
        return frequency;
    }
    return frequency >> (prescaler - 3U);
}

static uint32_t UART_F401_GetPCLK2(void)
{
    uint32_t frequency = SystemClock_GetFrequency();
    uint32_t prescaler = (RCC->CFGR & RCC_CFGR_PPRE2) >> RCC_CFGR_PPRE2_Pos;

    if (prescaler < 4U)
    {
        return frequency;
    }
    return frequency >> (prescaler - 3U);
}

static void UART_F401_EnableClock(USART_TypeDef *uart)
{
#if defined(USART1)
    if (uart == USART1)
    {
        RCC->APB2ENR |= RCC_APB2ENR_USART1EN;
        return;
    }
#endif
#if defined(USART2)
    if (uart == USART2)
    {
        RCC->APB1ENR |= RCC_APB1ENR_USART2EN;
        return;
    }
#endif
#if defined(USART6)
    if (uart == USART6)
    {
        RCC->APB2ENR |= RCC_APB2ENR_USART6EN;
        return;
    }
#endif
}

static uint32_t UART_F401_GetClock(USART_TypeDef *uart)
{
#if defined(USART1)
    if (uart == USART1) return UART_F401_GetPCLK2();
#endif
#if defined(USART2)
    if (uart == USART2) return UART_F401_GetPCLK1();
#endif
#if defined(USART6)
    if (uart == USART6) return UART_F401_GetPCLK2();
#endif
    return 0U;
}

static void UART_F401_EnableIRQ(USART_TypeDef *uart)
{
#if defined(USART1)
    if (uart == USART1) { NVIC_EnableIRQ(USART1_IRQn); return; }
#endif
#if defined(USART2)
    if (uart == USART2) { NVIC_EnableIRQ(USART2_IRQn); return; }
#endif
#if defined(USART6)
    if (uart == USART6) { NVIC_EnableIRQ(USART6_IRQn); return; }
#endif
}

void UART_HAL_Init(USART_TypeDef *uart, uint8_t tx_enable, uint8_t rx_enable,
                   uint32_t baudrate, uint8_t parity, uint8_t stop_bits)
{
    uint32_t clock;

    if ((uart == NULL) || (baudrate == 0U)) return;

    UART_F401_EnableClock(uart);
    uart->CR1 &= ~USART_CR1_UE;
    uart->CR1 = 0U;
    uart->CR2 = 0U;
    uart->CR3 = 0U;

    switch (parity)
    {
        case 0U: break;
        case 1U:
            uart->CR1 |= USART_CR1_M | USART_CR1_PCE;
            break;
        case 2U:
            uart->CR1 |= USART_CR1_M | USART_CR1_PCE | USART_CR1_PS;
            break;
        default: return;
    }

    switch (stop_bits)
    {
        case 0U: break;
        case 1U: uart->CR2 |= USART_CR2_STOP_1; break;
        default: return;
    }

    clock = UART_F401_GetClock(uart);
    if (clock == 0U) return;

    uart->BRR = (clock + (baudrate / 2U)) / baudrate;

    if (tx_enable != 0U) uart->CR1 |= USART_CR1_TE;
    if (rx_enable != 0U) uart->CR1 |= USART_CR1_RE;
    uart->CR1 |= USART_CR1_UE;
}

uint8_t UART_HAL_Rx_Ready(USART_TypeDef *uart)
{
    return ((uart != NULL) && ((uart->SR & USART_SR_RXNE) != 0U)) ? 1U : 0U;
}

uint8_t UART_HAL_Tx_Ready(USART_TypeDef *uart)
{
    return ((uart != NULL) && ((uart->SR & USART_SR_TXE) != 0U)) ? 1U : 0U;
}

uint8_t UART_HAL_Tx_Complete(USART_TypeDef *uart)
{
    return ((uart != NULL) && ((uart->SR & USART_SR_TC) != 0U)) ? 1U : 0U;
}

uint8_t UART_HAL_ReadByte(USART_TypeDef *uart)
{
    return (uart != NULL) ? (uint8_t)(uart->DR & 0xFFU) : 0U;
}

void UART_HAL_Rx_Interrupt_Enable(USART_TypeDef *uart)
{
    if (uart == NULL) return;
    uart->CR1 |= USART_CR1_RXNEIE;
    UART_F401_EnableIRQ(uart);
}

void UART_HAL_Rx_Interrupt_Disable(USART_TypeDef *uart)
{
    if (uart != NULL) uart->CR1 &= ~USART_CR1_RXNEIE;
}

void UART_HAL_Tx_Interrupt_Enable(USART_TypeDef *uart)
{
    if (uart == NULL) return;
    uart->CR1 |= USART_CR1_TXEIE;
    UART_F401_EnableIRQ(uart);
}

void UART_HAL_Tx_Interrupt_Disable(USART_TypeDef *uart)
{
    if (uart != NULL) uart->CR1 &= ~USART_CR1_TXEIE;
}

/* DMA is intentionally disabled in the F401 board configuration. */
void UART_HAL_DMA_Tx_Init(USART_TypeDef *uart, uint8_t channel, uint32_t request)
{
    (void)uart; (void)channel; (void)request;
}

void UART_HAL_DMA_Rx_Init(USART_TypeDef *uart, uint8_t channel, uint32_t request)
{
    (void)uart; (void)channel; (void)request;
}

void UART_HAL_WriteChar(USART_TypeDef *uart, char ch)
{
    if (uart == NULL) return;
    while ((uart->SR & USART_SR_TXE) == 0U) { }
    uart->DR = (uint8_t)ch;
}

void UART_HAL_Write(USART_TypeDef *uart, const uint8_t *data, uint32_t length)
{
    uint32_t i;
    if ((uart == NULL) || (data == NULL)) return;

    for (i = 0U; i < length; ++i)
    {
        while ((uart->SR & USART_SR_TXE) == 0U) { }
        uart->DR = data[i];
    }
    while ((uart->SR & USART_SR_TC) == 0U) { }
}

void UART_HAL_DMA_Write(USART_TypeDef *uart, const uint8_t *data, uint32_t length)
{
    (void)uart; (void)data; (void)length;
}

bool UART_HAL_Rx_IRQHandler(USART_TypeDef *uart, uint8_t *data)
{
    uint32_t sr;

    if ((uart == NULL) || (data == NULL))
    {
        return false;
    }

    sr = uart->SR;
    if ((sr & (USART_SR_RXNE | USART_SR_ORE)) == 0U)
    {
        return false;
    }

    /* Reading SR then DR clears RXNE and ORE, including an ORE-only IRQ. */
    *data = (uint8_t)(uart->DR & 0xFFU);
    return ((sr & USART_SR_RXNE) != 0U);
}
