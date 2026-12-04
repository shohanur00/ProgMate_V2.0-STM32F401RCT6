#ifndef BOARD_F401_FIRMWARE_H
#define BOARD_F401_FIRMWARE_H

#include "stm32_device.h"
#include "cdefs/cdefs.h"

#define LOG_USE_UART                 ENABLE
#define LOG_USE_FLASH                DISABLE
#define LOG_USE_USB                  DISABLE
#define LOG_USE_RTT                  DISABLE
#define LOG_UART_INSTANCE            1U
#define LOG_UART_BAUDRATE            115200U
#define LOG_UART_PARITY              UART_PARITY_NONE
#define LOG_UART_STOP_BITS           UART_STOPBITS_1
#define LOG_UART_TX_PORT             GPIOA
#define LOG_UART_TX_PIN              9U

/* Target-facing SWD pins. PA13/PA14 remain reserved for the programmer's own SWD. */
#define SWD_SWCLK_PORT               GPIOB
#define SWD_SWCLK_PIN                0U
#define SWD_SWDIO_PORT               GPIOB
#define SWD_SWDIO_PIN                1U
#define SWD_LINE_RESET_CYCLES        56U
#define SWD_TURNAROUND_CYCLES        1U

/* USB OTG FS: PA11=DM, PA12=DP, AF10. */
#define USB_DM_PORT                  GPIOA
#define USB_DM_PIN                   11U
#define USB_DP_PORT                  GPIOA
#define USB_DP_PIN                   12U
#define USB_GPIO_AF                  10U

/* Black Pill onboard LED; polarity/drive must be confirmed against board revision. */
#define LED_PORT                     GPIOC
#define LED_PIN                      13U

#endif
