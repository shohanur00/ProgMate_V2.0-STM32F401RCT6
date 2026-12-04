# Changelog

## Unreleased — STM32F401RCT6 port

- Created the F401RCT6 port repository without modifying the original ProgMate repository.
- Recorded source baseline: usb_implement at 7ae101583e69e9b223940a8aca4ac5021f63202b.
- Added the initial board pin plan: PA11/PA12 USB, PA9/PA10 USART1, PC13 LED, PB0/PB1 target SWD.
- Documented the 25 MHz HSE to 84 MHz SYSCLK / 48 MHz USB PLL design candidate.
- Identified the required F401 USB OTG FS FIFO backend and the non-uniform Flash-sector bootloader partition issue.
- Firmware source import, MCU-specific implementation, builds, host tests and hardware validation remain pending.


## 2026-12-05 — F401 port foundation

- Imported the audited source snapshot from ProgMate commit `7ae1015`.
- Added ST CMSIS device support and startup files for STM32F401xC.
- Added a project-level MCU device selector and switched board selection to STM32F401RCT6.
- Added an 84 MHz F401 clock configuration for a 25 MHz HSE crystal, with PLLQ=48 MHz for USB and bounded oscillator/PLL waits.
- Added F401 board pin definitions: USB PA11/PA12, boot UART PA9/PA10, target SWD PB0/PB1, onboard LED PC13.
- Added F401 GPIO clock gating, TimeCore TIM2 clock mapping, and SWD timer mapping to TIM5.
- Added an F401 USART register backend (DMA remains intentionally disabled).
- Added an F401 sector-based bootloader Flash driver and a proposed sector-safe memory map.
- Added an F401 linker script with 64 KiB SRAM and no G431 CCM region.

### Verification status

- Source import workflow: passed.
- ARM cross-build: not run; `arm-none-eabi-gcc` is not installed in the current execution environment.
- Host tests: not run for the new F401 Flash driver yet.
- USB enumeration and all board-level behavior: not hardware-validated.
- Bootloader Flash update: blocked until the new sector driver is tested and CMake selects it.


- Added host-only tests for F401 sector boundaries and erase-range protection; GitHub Actions run `47412471810` passed.
- Updated CMake to select F401 startup, CMSIS system initialization, linker script, clock, UART, and bootloader Flash sources. Firmware USB backend selection remains pending.


- Reworked the logger UART backend to use the MCU-specific UART HAL instead of G4-only ISR/TDR registers.
- USB48 readiness now requires an HSE-derived PLLQ clock; HSI fallback may keep the CPU running but will not be treated as USB-clock-valid.
- F401 BOOTLOADER cross-build passed (GitHub Actions run `47413311147`): Flash 9,200 B / 16 KiB; RAM 4,152 B / 64 KiB. Build warnings remain; no hardware test has been performed.


## 2026-12-05 — F401 firmware build and USB backend

- Implemented the STM32F401 OTG FS FIFO-mode device backend using the internal FS PHY, EP0 setup reception, endpoint FIFO allocation, transfer cancellation, suspend/resume and bus-reset recovery.
- Connected the CDC ACM application to the F401 backend.
- Removed blocking startup SWD test programming and forced reset so the USB device can initialize promptly.
- Switched CMake/startup/linker/clock/UART/Flash selections to F401 for BOOTLOADER, MAIN and FULL.
- Fixed the F401 Flash layout to 16 KiB bootloader + 112 KiB application + 128 KiB metadata sector.
- Corrected the F401 unique-ID address and validated the HSE-derived 48 MHz PLL configuration before USB initialization.
- Added host tests for F401 Flash sector protection and USB CDC descriptors.
- ARM cross-builds passed for BOOTLOADER, MAIN and FULL; host tests passed. See REPORT.md for exact memory use.
- Physical USB enumeration, SWD target programming and Flash erase/program remain unverified because no physical Black Pill is connected to this build environment.
