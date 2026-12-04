#include "logger_uart.h"

#include "board.h"
#include "uart/uart_hal.h"

#if LOG_USE_UART == ENABLE
static USART_TypeDef *LOG_UART_GetInstance(void)
{
#if LOG_UART_INSTANCE == 1U
    return USART1;
#elif LOG_UART_INSTANCE == 2U
    return USART2;
#elif LOG_UART_INSTANCE == 6U
    return USART6;
#else
#error "Unsupported UART instance for STM32F401 logger"
#endif
}
#endif

void LOG_UART_Init(void)
{
#if LOG_USE_UART == ENABLE
    UART_HAL_Init(LOG_UART_GetInstance(), 1U, 0U,
                  LOG_UART_BAUDRATE, LOG_UART_PARITY,
                  LOG_UART_STOP_BITS);
#endif
}

void LOG_UART_Deinit(void)
{
#if LOG_USE_UART == ENABLE
    USART_TypeDef *uart = LOG_UART_GetInstance();
    if (uart != NULL) uart->CR1 &= ~USART_CR1_UE;
#endif
}

void LOG_UART_Write(const char *buffer, size_t length)
{
#if LOG_USE_UART == ENABLE
    if ((buffer != NULL) && (length != 0U))
        UART_HAL_Write(LOG_UART_GetInstance(),
                       (const uint8_t *)buffer, (uint32_t)length);
#else
    (void)buffer;
    (void)length;
#endif
}
