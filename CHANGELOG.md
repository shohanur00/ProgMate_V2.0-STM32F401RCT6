# Changelog

## Unreleased — STM32F401RCT6 port

- Created the F401RCT6 port repository without modifying the original ProgMate repository.
- Recorded source baseline: usb_implement at 7ae101583e69e9b223940a8aca4ac5021f63202b.
- Added the initial board pin plan: PA11/PA12 USB, PA9/PA10 USART1, PC13 LED, PB0/PB1 target SWD.
- Documented the 25 MHz HSE to 84 MHz SYSCLK / 48 MHz USB PLL design candidate.
- Identified the required F401 USB OTG FS FIFO backend and the non-uniform Flash-sector bootloader partition issue.
- Firmware source import, MCU-specific implementation, builds, host tests and hardware validation remain pending.

## F401 implementation progress

- Imported 226 of 227 source blobs from the audited `usb_implement` baseline; excluded the optional G431 SVD file.
- Added official STM32F401xC CMSIS device/system files, startup vector and F401 linker memory map.
- Added 25 MHz HSE / 84 MHz SYSCLK / 48 MHz PLLQ clock setup with bounded waits and HSI fallback.
- Ported GPIO, USART1/logger register handling and SWD timer clock derivation.
- Added F401 Flash sector erase and byte programming with a sector-safe 16 KiB / 112 KiB / 128 KiB layout.
- Fixed final firmware chunk write length and application end-range validation.
- Added CI cross-build workflow for FULL, BOOTLOADER and MAIN.
- USB OTG FS backend is explicitly unsupported pending the FIFO/endpoint/IRQ implementation; USB enumeration is not yet available.

- CI cross-build passed FULL, BOOTLOADER and MAIN at `7d5121ab248720e6c73760247e68285b08cdcc4d`; memory usage: FULL 55,384 B Flash / 6,992 B RAM, BOOTLOADER 8,816 B / 4,152 B, MAIN 55,384 B / 6,992 B.
- Added a follow-up CMSIS guard for the application vector-table base macro; rerun pending.

- Added DWT cycle-counter timeouts for F401 Flash idle/program operations (10 ms) and sector erase (3 s), sized to cover the datasheet's maximum 128 KiB sector erase time.
- Final CI run #47414433535 passed all three variants after the DWT timeout update. BOOTLOADER Flash usage is 8,864 B / 16 KiB.
