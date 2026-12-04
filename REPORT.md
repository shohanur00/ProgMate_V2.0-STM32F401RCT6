# ProgMate V2.0 — STM32F401RCT6 Port Report

## Current state

**Port foundation in progress. No firmware image has been built or hardware-validated yet.**

### Source baseline

- Original repository: `shohanur00/ProgMate`
- Audited source commit imported: `7ae101583e69e9b223940a8aca4ac5021f63202b`
- Destination repository: `shohanur00/ProgMate_V2.0-STM32F401RCT6`
- Import commit: `131aaa111804010545dda757afe85cf893b82dc9`
- Original repository was not modified.

### Implemented in destination

- ST CMSIS F401xC device header, system header/source, and GCC startup vector.
- `stm32_device.h` MCU-family selector.
- F401 board configuration headers and board selection.
- 25 MHz HSE / 84 MHz SYSCLK clock setup candidate:
  - PLLM=25, PLLN=336, PLLP=4, PLLQ=7.
  - AHB=84 MHz, APB1=42 MHz, APB2=84 MHz.
  - PLLQ output=48 MHz.
  - HSE crystal mode, bounded waits, HSI PLL fallback.
- F401 GPIO AHB1 clock gating.
- TimeCore TIM2 APB1 clock mapping.
- SWD timer moved to TIM5 at an 84 MHz timer input clock.
- F401 USART1/2/6 register backend; DMA intentionally no-op/disabled.
- F401 sector-based internal Flash driver.
- F401 linker script: 256 KiB Flash, 64 KiB SRAM, no CCM.
- Proposed sector-safe partition documented in `docs/F401_FLASH_LAYOUT.md`.

### Proposed internal Flash partition

| Region | Address | Size |
|---|---:|---:|
| Bootloader | 0x08000000 | 16 KiB |
| Main application | 0x08004000 | 112 KiB |
| Metadata sector | 0x08020000 | 128 KiB |

Application erase is restricted to sectors 1–4; metadata erase is restricted to sector 5. The old independent 2 KiB application-data region is not retained.

## Not yet complete

- CMake now selects F401 startup, linker, CMSIS system source, clock, UART, and bootloader Flash sources. Firmware USB backend selection remains pending.
- Remaining peripheral register dependencies need porting/review.
- STM32F401 OTG FS USB backend is not implemented yet; the PC-facing firmware build is therefore not ready.
- F401 host tests for sector boundaries and erase-range protection pass in GitHub Actions. Actual Flash erase/program timing and data retention remain untested on hardware.
- F401 BOOTLOADER cross-build passed with ARM GNU toolchain (GitHub Actions run `47413311147`, source commit `8e7cd22`). The link report used 9,200 B of 16 KiB Flash (56.15%) and 4,152 B of 64 KiB SRAM (6.34%).
- MAIN/FULL firmware cross-builds, map-file review, and hardware validation remain pending.
- No physical Black Pill board validation has been performed.
- PC USB enumeration is not yet claimed or verified.

## Build environment note

The ARM cross-build was run on GitHub Actions with `arm-none-eabi-gcc`. The local execution environment itself does not have that toolchain.

## Safety

Do not flash the current repository state to the STM32F401RCT6 as a production bootloader/firmware. The F401 port is incomplete, and USB plus final CMake integration remain outstanding.
