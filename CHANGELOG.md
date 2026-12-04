# Changelog

## Unreleased — STM32F401RCT6 port

- Created the F401RCT6 port repository without modifying the original ProgMate repository.
- Recorded source baseline: usb_implement at 7ae101583e69e9b223940a8aca4ac5021f63202b.
- Added the initial board pin plan: PA11/PA12 USB, PA9/PA10 USART1, PC13 LED, PB0/PB1 target SWD.
- Documented the 25 MHz HSE to 84 MHz SYSCLK / 48 MHz USB PLL design candidate.
- Identified the required F401 USB OTG FS FIFO backend and the non-uniform Flash-sector bootloader partition issue.
- Firmware source import, MCU-specific implementation, builds, host tests and hardware validation remain pending.
