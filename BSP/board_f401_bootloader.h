#ifndef BOARD_F401_BOOTLOADER_H
#define BOARD_F401_BOOTLOADER_H

#include "stm32_device.h"
#include "cdefs/cdefs.h"

#define BL_LED_NOT_CONNECTED_BLINK_TIME  50U
#define BL_LED_PROGRAMMING_BLINK_TIME    20U
#define BL_LED_ERROR_BLINK_TIME          500U

#define BL_STARTUP_WAIT_TIME             5000U
#define BL_PROGRAMMING_TIMEOUT           20000U

#define LOG_USE_UART                     DISABLE
#define LOG_USE_FLASH                    DISABLE
#define LOG_USE_USB                      DISABLE
#define LOG_USE_RTT                      DISABLE
#define LOG_UART_INSTANCE                1U
#define LOG_UART_BAUDRATE                115200U
#define LOG_UART_PARITY                  UART_PARITY_NONE
#define LOG_UART_STOP_BITS               UART_STOPBITS_1
#define LOG_UART_TX_PORT                 NULL
#define LOG_UART_TX_PIN                  0U

#define BOOTLOADER_USE_UART              ENABLE
#define BOOTLOADER_USE_USB               DISABLE
#define BOOTLOADER_USE_OTA               DISABLE
#define BOOTLOADER_UART_INSTANCE         1U
#define BOOTLOADER_UART_TX_ENABLE        ENABLE
#define BOOTLOADER_UART_TX_INTERRUPT     DISABLE
#define BOOTLOADER_UART_RX_ENABLE        ENABLE
#define BOOTLOADER_UART_RX_INTERRUPT     ENABLE
#define BOOTLOADER_UART_BAUDRATE         115200U
#define BOOTLOADER_UART_PARITY           UART_PARITY_NONE
#define BOOTLOADER_UART_STOP_BITS        UART_STOPBITS_1
#define BOOTLOADER_UART_TX_PORT          GPIOA
#define BOOTLOADER_UART_TX_PIN           9U
#define BOOTLOADER_UART_RX_PORT          GPIOA
#define BOOTLOADER_UART_RX_PIN           10U
#define BOOTLOADER_UART_DMA_TX_ENABLE    DISABLE
#define BOOTLOADER_UART_DMA_RX_ENABLE    DISABLE
#define BOOTLOADER_UART_DMA_TX_CHANNEL  1U
#define BOOTLOADER_UART_DMA_RX_CHANNEL  2U
#define BOOTLOADER_UART_DMA_TX_REQUEST  DISABLE
#define BOOTLOADER_UART_DMA_RX_REQUEST  DISABLE

#define USB_DM_PORT                      GPIOA
#define USB_DM_PIN                       11U
#define USB_DP_PORT                      GPIOA
#define USB_DP_PIN                       12U
#define USB_GPIO_AF                      10U

#define LED_PORT                         GPIOC
#define LED_PIN                          13U

#endif
