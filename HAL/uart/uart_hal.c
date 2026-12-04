#include "uart_hal.h"
#include <stddef.h>
#include "systemclock/systemclock.h"

static void UART_HAL_EnableClock(USART_TypeDef *uart)
{
    if (uart == USART1) RCC->APB2ENR |= RCC_APB2ENR_USART1EN;
#if defined(USART2)
    else if (uart == USART2) RCC->APB1ENR |= RCC_APB1ENR_USART2EN;
#endif
#if defined(USART3)
    else if (uart == USART3) RCC->APB1ENR |= RCC_APB1ENR_USART3EN;
#endif
#if defined(USART6)
    else if (uart == USART6) RCC->APB2ENR |= RCC_APB2ENR_USART6EN;
#endif
}

static uint32_t UART_HAL_GetClockHz(USART_TypeDef *uart)
{
    uint32_t hclk = SystemClock_GetFrequency();
    if ((uart == USART1)
#if defined(USART6)
        || (uart == USART6)
#endif
       ) return hclk; /* APB2 prescaler = 1 */
    return hclk / 2U; /* APB1 prescaler = 2 */
}

static void UART_HAL_EnableIRQ(USART_TypeDef *uart)
{
    if (uart == USART1) NVIC_EnableIRQ(USART1_IRQn);
#if defined(USART2)
    else if (uart == USART2) NVIC_EnableIRQ(USART2_IRQn);
#endif
#if defined(USART3)
    else if (uart == USART3) NVIC_EnableIRQ(USART3_IRQn);
#endif
#if defined(USART6)
    else if (uart == USART6) NVIC_EnableIRQ(USART6_IRQn);
#endif
}

void UART_HAL_Init(USART_TypeDef *uart, uint8_t tx_enable, uint8_t rx_enable,
                   uint32_t baudrate, uint8_t parity, uint8_t stop_bits)
{
    uint32_t clock_hz;
    if ((uart == NULL) || (baudrate == 0U)) return;

    UART_HAL_EnableClock(uart);
    uart->CR1 &= ~USART_CR1_UE;
    uart->CR1 = 0U;
    uart->CR2 = 0U;
    uart->CR3 = 0U;

    switch (parity)
    {
        case 0U: break; /* none: 8 data bits */
        case 1U: uart->CR1 |= USART_CR1_M | USART_CR1_PCE; break;
        case 2U: uart->CR1 |= USART_CR1_M | USART_CR1_PCE | USART_CR1_PS; break;
        default: return;
    }

    switch (stop_bits)
    {
        case 0U: break; /* one stop bit */
        case 1U: uart->CR2 |= USART_CR2_STOP_1; break;
        default: return;
    }

    clock_hz = UART_HAL_GetClockHz(uart);
    uart->BRR = (clock_hz + (baudrate / 2U)) / baudrate;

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
    return (uart != NULL) ? (uint8_t)uart->DR : 0U;
}

void UART_HAL_Rx_Interrupt_Enable(USART_TypeDef *uart)
{
    if (uart == NULL) return;
    uart->CR1 |= USART_CR1_RXNEIE;
    UART_HAL_EnableIRQ(uart);
}

void UART_HAL_Rx_Interrupt_Disable(USART_TypeDef *uart)
{
    if (uart != NULL) uart->CR1 &= ~USART_CR1_RXNEIE;
}

void UART_HAL_Tx_Interrupt_Enable(USART_TypeDef *uart)
{
    if (uart == NULL) return;
    uart->CR1 |= USART_CR1_TXEIE;
    UART_HAL_EnableIRQ(uart);
}

void UART_HAL_Tx_Interrupt_Disable(USART_TypeDef *uart)
{
    if (uart != NULL) uart->CR1 &= ~USART_CR1_TXEIE;
}

/* DMA is deliberately disabled for the initial F401 port. */
void UART_HAL_DMA_Tx_Init(USART_TypeDef *uart, uint8_t channel, uint32_t request)
{
    (void)uart; (void)channel; (void)request;
}

void UART_HAL_DMA_Rx_Init(USART_TypeDef *uart, uint8_t channel, uint32_t request)
{
    (void)uart; (void)channel; (void)request;
}

void UART_HAL_DMA_Write(USART_TypeDef *uart, const uint8_t *data, uint32_t length)
{
    (void)uart; (void)data; (void)length;
}

void UART_HAL_WriteChar(USART_TypeDef *uart, char ch)
{
    if (uart == NULL) return;
    while ((uart->SR & USART_SR_TXE) == 0U) {}
    uart->DR = (uint8_t)ch;
}

void UART_HAL_Write(USART_TypeDef *uart, const uint8_t *data, uint32_t length)
{
    uint32_t i;
    if ((uart == NULL) || (data == NULL)) return;
    for (i = 0U; i < length; ++i)
    {
        while ((uart->SR & USART_SR_TXE) == 0U) {}
        uart->DR = data[i];
    }
    while ((uart->SR & USART_SR_TC) == 0U) {}
}

bool UART_HAL_Rx_IRQHandler(USART_TypeDef *uart, uint8_t *data)
{
    if ((uart == NULL) || (data == NULL)) return false;
    if ((uart->SR & USART_SR_RXNE) == 0U) return false;
    *data = (uint8_t)(uart->DR & 0xFFU);
    return true;
}
