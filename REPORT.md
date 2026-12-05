# ProgMate V2.0 — STM32F401RCT6 Port Report

## Current status

**Software port and CI validation complete:** BOOTLOADER, MAIN and FULL Release builds pass; Debug FULL passes; all 14 host regression suites pass. Physical Black Pill validation remains outstanding.

## Repository boundary

- Destination: `shohanur00/ProgMate_V2.0-STM32F401RCT6`
- Source baseline: `shohanur00/ProgMate`, branch `usb_implement`, commit `7ae101583e69e9b223940a8aca4ac5021f63202b`
- The original source repository remains unchanged. Its branch head is still the audited baseline commit.
- All code, docs and CI changes are in the destination repository only.

## Implemented

- STM32F401xC CMSIS/device header, system source, startup/vector table and linker layout (256 KiB Flash / 64 KiB SRAM).
- 25 MHz HSE PLL setup: PLLM=25, PLLN=336, PLLP=4, PLLQ=7; 84 MHz SYSCLK, APB1 42 MHz, APB2 84 MHz and 48 MHz USB clock.
- Safe PLL reconfiguration after bootloader handoff; F401 voltage scale 2 and Flash latency.
- VTOR derived from the linked vector-table symbol, so MAIN starts at 0x08004000 and BOOTLOADER/FULL at 0x08000000.
- F401 GPIO AHB1 mapping, USART1/2/6 backend, USART1 boot UART PA9/PA10, TimeCore TIM2 and SWD timer TIM5.
- Target-facing SWD PB0/PB1, programmer debug PA13/PA14 reserved, LED PC13.
- F401 sector-based bootloader Flash driver with range protection, datasheet-based erase timeout margin and instruction/data cache maintenance.
- Sector-safe partition: sector 0 bootloader, sectors 1–4 application (112 KiB), sector 5 metadata (128 KiB).
- F401 OTG FS FIFO-mode backend, integrated with portable USB core/control/device/endpoint layers and CDC ACM.
- USB command bridge/application supports device information, target identification, package upload, program, verify, erase and target reset.
- CDC serial string generated from the F401 96-bit unique ID; firmware logs SYSCLK and USB initialization errors on UART.
- Windows local build instructions and a Black Pill hardware bring-up checklist.

## Verified cross-builds

**PASS** [GitHub Actions run 47452784304](https://github.com/shohanur00/ProgMate_V2.0-STM32F401RCT6/actions/runs/47452784304)

| Target | Flash used | Flash region | RAM used | RAM free after .bss |
|---|---:|---:|---:|---:|
| BOOTLOADER Release | 9,548 B | 16 KiB | 4,152 B | 62,924 B |
| MAIN Release | 27,868 B | 112 KiB | 47,112 B | 19,964 B |
| FULL Release | 27,868 B | 256 KiB | 47,112 B | 19,964 B |
| FULL Debug | 47,124 B | 256 KiB | approx. 46 KiB | 19,968 B |

All four jobs verified ARM ELF architecture, vector-table placement and at least 4 KiB free RAM after .bss. ELF, BIN, HEX and MAP artifacts were uploaded for the three Release targets; Debug FULL ELF/BIN/HEX/MAP was also uploaded.

## Host regression tests

**14 / 14 suites passed** [GitHub Actions run 47452592597](https://github.com/shohanur00/ProgMate_V2.0-STM32F401RCT6/actions/runs/47452592597)

Suites: CRC32, F401 Flash layout, package reader, STM32G0 Flash, STM32G0 target, storage, streaming programming, USB CDC class, USB CDC descriptors, USB command, USB command app, USB command CDC bridge, USB command SWD target and USB control.

These tests validate portable logic and the F401 Flash geometry helper. They do not emulate the F401 OTG FS peripheral or replace physical-board testing.

## Known limitations

- USB package staging currently uses a 40 KiB RAM buffer. Larger target images need the planned external storage/streaming path.
- USB VID/PID defaults to temporary reserved bench placeholder `0xFFFF:0x0001`; replace with a legitimately assigned VID/PID before product distribution.
- CI builds use Release for BOOTLOADER/MAIN/FULL and Debug for FULL. Debug BOOTLOADER and Debug MAIN are not in the current matrix.
- Physical USB enumeration, 84/48 MHz clock measurement, UART operation, target SWD programming and actual F401 internal Flash erase/program have not been performed.

## First hardware test

Use the **FULL** image for the first standalone USB test. Do not flash MAIN as a standalone image: MAIN is linked at 0x08004000 and is intended for the bootloader layout. Follow `docs/F401_HARDWARE_BRINGUP.md`.

No firmware from this software-only port should be considered production-ready until the physical hardware checklist is completed.
