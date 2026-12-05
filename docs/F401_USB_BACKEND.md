# STM32F401 OTG FS USB device backend

## Scope

The F401 port uses the STM32F401 OTG FS peripheral in device mode with its embedded full-speed PHY and internal endpoint FIFOs. The G431 PMA backend is not selected by the F401 CMake target.

The backend implements the existing `USB_HAL_Driver_t` contract. Chapter 9 control requests, CDC ACM requests, descriptors and ProgMate command framing remain in the portable USB core/class/application layers.

## Pin and clock requirements

| Signal | MCU pin | Configuration |
|---|---|---|
| USB DM | PA11 | AF10, OTG_FS_DM |
| USB DP | PA12 | AF10, OTG_FS_DP |
| VBUS sensing | Disabled | `GCCFG.NOVBUSSENS=1`; PA9 remains available for USART1_TX |
| Boot/logger UART TX | PA9 | AF7, USART1_TX |
| Boot UART RX | PA10 | AF7, USART1_RX |

USB requires a valid 48 MHz PLLQ clock. For the user-reported 25 MHz HSE crystal the configured PLL is M=25, N=336, P=4, Q=7. The firmware refuses to start USB when HSE is unavailable or the PLL configuration does not match this exact 48 MHz design. An HSI fallback can keep the CPU running but is not accepted as a USB clock source.

## FIFO allocation

The F401 OTG FS core provides 320 32-bit FIFO words. The backend assigns:

| FIFO | Start word | Depth |
|---|---:|---:|
| RX | 0 | 128 |
| EP0 TX | 128 | 64 |
| EP1 TX (CDC notification) | 192 | 16 |
| EP2 TX (CDC bulk IN) | 208 | 64 |

The allocation uses 272 words and stays within the 320-word FIFO memory. CDC data OUT uses the shared RX FIFO.

## Endpoint map

| Endpoint | Direction | Type | Max packet |
|---|---|---|---:|
| EP0 | IN + OUT | Control | 64 |
| EP1 | IN | Interrupt notification | 8 |
| EP2 | IN | Bulk | 64 |
| EP2 | OUT | Bulk | 64 |

The backend uses FIFO mode without DMA. IN transfers are loaded in FIFO words and completed on XFRC; OUT packets are drained from the RX status/FIFO path and delivered as one logical transfer completion. EP0 SETUP reception uses the OTG setup packet count and is re-armed after control transactions. Transfer cancellation disables the endpoint and flushes its IN FIFO before the caller may reuse the transfer buffer.

## Host-side checks

The host descriptor test checks the device descriptor, configuration total length, two CDC interfaces, notification/bulk endpoint addresses, and language/string descriptors. The F401 cross-build compiles the OTG backend in both MAIN and FULL targets.

These checks do not emulate the OTG peripheral and do not prove electrical enumeration.

## Required Black Pill validation

1. Confirm the board has a 25 MHz HSE crystal and measure SYSCLK/PLLQ.
2. Confirm PA11/PA12 connect to the USB connector and no board-level routing conflict exists.
3. Connect directly to a Windows PC with a known-good data cable.
4. Check Device Manager for the USB composite/CDC device and inspect the VID/PID.
5. Capture enumeration requests: GET_DESCRIPTOR (device/config/string), SET_ADDRESS, SET_CONFIGURATION.
6. Open the CDC COM port and test CDC line coding/control-line requests and sustained bulk IN/OUT.
7. Repeat disconnect/reconnect, bus reset and suspend/resume tests.

## USB identity warning

The current default VID/PID values are bench-test placeholders. They are not a production identity. Before distributing hardware or firmware, use a VID/PID legitimately assigned to the product owner and update the device descriptor configuration.

## Current status

- F401 OTG FS backend: implemented and cross-compiled.
- CDC descriptor host tests: passed.
- Physical enumeration and COM-port traffic: not yet hardware-verified.


## Additional integration details

- OUT data for EP0/EP2 is drained from the shared OTG RX FIFO0; endpoint-specific FIFO addresses are used only for IN transfers.
- CDC class OUT requests with no data stage (notably SET_CONTROL_LINE_STATE) now complete with the required zero-length STATUS IN; class IN no-data requests complete with STATUS OUT.
- The CDC serial string is generated from the F401 96-bit unique device ID.
- The current 0xFFFF:0x0001 VID/PID is a bench placeholder only; replace it with a legitimately assigned VID/PID before distribution.
- The USB command application currently stages one package in a 40 KiB RAM buffer. Larger target images require the planned external storage/streaming path.
