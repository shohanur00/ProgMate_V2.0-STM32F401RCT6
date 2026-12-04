# Changelog

## 2026-12-05 — STM32F401RCT6 port

- Created `ProgMate_V2.0-STM32F401RCT6` as a separate repository. The original `shohanur00/ProgMate` repository remains untouched.
- Imported the audited `usb_implement` source snapshot at commit `7ae101583e69e9b223940a8aca4ac5021f63202b`.
- Added STM32F401xC CMSIS device support, startup vector, system initialization and a 256 KiB Flash / 64 KiB SRAM linker script.
- Added the 25 MHz HSE PLL configuration for 84 MHz SYSCLK and 48 MHz USB PLLQ. USB initialization rejects HSI fallback and mismatched PLL parameters.
- Ported board pin selection, GPIO AHB1, USART1/2/6, TimeCore TIM2 and SWD timer TIM5.
- Assigned PA11/PA12 to USB, PA9/PA10 to USART1, PC13 to the board LED and PB0/PB1 to target-facing SWD.
- Implemented F401 sector-based internal Flash erase/program with sector 0 bootloader, sectors 1–4 application and sector 5 metadata. Removed the unsafe legacy 2 KiB app-data partition.
- Added F401 OTG FS device backend in FIFO mode with internal FS PHY, EP0 control transfers, CDC endpoints, cancellation and bus-reset handling.
- Connected the CDC ACM application to the F401 backend and removed blocking SWD self-programming from firmware startup.
- Added host tests for F401 Flash geometry/range guards and USB CDC descriptors.
- Added GitHub Actions cross-build matrix for BOOTLOADER, MAIN and FULL.

## Verification

- ARM cross-build matrix passed: [run 47416617269](https://github.com/shohanur00/ProgMate_V2.0-STM32F401RCT6/actions/runs/47416617269).
- Host Flash geometry and USB CDC descriptor tests passed: [run 47417449499](https://github.com/shohanur00/ProgMate_V2.0-STM32F401RCT6/actions/runs/47417449499).
- Physical USB enumeration, clock measurement, SWD target programming and internal Flash erase/program have not been performed. These require the actual Black Pill hardware.
