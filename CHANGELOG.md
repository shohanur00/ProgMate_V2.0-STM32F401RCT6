# Changelog

## 2026-12-05 — STM32F401RCT6 port

### Source and MCU port

- Created a separate destination repository and imported the audited `usb_implement` source snapshot at `7ae101583e69e9b223940a8aca4ac5021f63202b`.
- All changes are confined to `shohanur00/ProgMate_V2.0-STM32F401RCT6`; the original `shohanur00/ProgMate` repository has not been modified.
- Added STM32F401xC CMSIS device support, startup/vector table, system initialization, and a 256 KiB Flash / 64 KiB SRAM linker layout.
- Added a 25 MHz HSE PLL configuration for 84 MHz SYSCLK and 48 MHz USB PLLQ, including bounded startup waits, HSI fallback for CPU operation, and rejection of non-HSE-derived USB clock.
- Added safe PLL reconfiguration when MAIN is entered from the bootloader; set VTOR from the linked vector table for BOOTLOADER, MAIN and FULL.
- Ported GPIO AHB1 clocking, USART1/2/6, TimeCore TIM2, SWD timer TIM5, and logger UART access through the MCU-specific HAL.
- Assigned PA11/PA12 to USB, PA9/PA10 to USART1, PC13 to the LED, and PB0/PB1 to target-facing SWD. Added SWCLK pull-down and SWDIO pull-up.
- Added F401 sector-based internal Flash erase/program, erase timeouts, cache maintenance and range protection. Partition: sector 0 bootloader, sectors 1–4 application, sector 5 metadata.
- Made application handoff stack-safe, with vector relocation, NVIC cleanup and terminal assembly branch.

### USB and command path

- Added the STM32F401 OTG FS FIFO-mode backend using the internal full-speed PHY.
- Integrated EP0 control, IN/OUT endpoints, cancellation, stalls, reset and suspend/resume with the portable USB core.
- Added CDC ACM descriptors/endpoints and connected the USB command parser, CDC bridge and command application.
- Fixed shared RX FIFO0 handling for all OUT endpoints.
- Fixed class/vendor no-data control transfers so the required opposite-direction status stage is sent.
- Added a unique CDC serial string derived from the MCU's 96-bit unique ID.
- Firmware logs SYSCLK and USB initialization failures over the configured UART.
- Current package staging is limited to 40 KiB RAM; larger target images require the planned external-storage/streaming path.
- Bench VID/PID remains the temporary reserved placeholder `0xFFFF:0x0001`; replace before product distribution.

### Tests and CI

- Added F401 Flash sector/range host tests.
- Updated the streaming-program host fixture to the current target flash operations API.
- Added hardware-operation stubs for USB command-app host tests.
- Added host regression workflow covering 14 standalone suites.
- Added cross-build workflow for BOOTLOADER, MAIN and FULL Release plus FULL Debug, including ELF architecture, vector-table address and minimum RAM-headroom checks.
- Added Black Pill hardware bring-up checklist and Windows local build instructions.

## Latest verified software results

- Host regression suite: 14/14 suites passed, [GitHub Actions run 47452394383](https://github.com/shohanur00/ProgMate_V2.0-STM32F401RCT6/actions/runs/47452394383).
- Latest cross-build: BOOTLOADER, MAIN and FULL Release plus FULL Debug passed, [GitHub Actions run 47452784304](https://github.com/shohanur00/ProgMate_V2.0-STM32F401RCT6/actions/runs/47452784304).
- In that cross-build: BOOTLOADER used 9,548 B Flash / 4,152 B RAM; MAIN/FULL Release used 27,868 B Flash / 47,112 B RAM; FULL Debug used 47,124 B Flash / about 46 KiB RAM. Vector addresses and at least 4 KiB free-RAM checks passed.
- Physical USB enumeration, measured clock frequencies, USART operation, target SWD programming, and real internal Flash erase/program remain unverified on the physical Black Pill.
- Debug FULL is not part of the current CI matrix.
