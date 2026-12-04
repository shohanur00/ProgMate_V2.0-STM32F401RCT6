# ProgMate V2.0 — STM32F401RCT6

Bare-metal STM32 standalone programmer port for the STM32F401RCT6 Black Pill (LQFP64).

**Port branch:** `port/stm32f401rct6`  
**Source baseline:** `shohanur00/ProgMate`, branch `usb_implement`, commit `7ae101583e69e9b223940a8aca4ac5021f63202b`.

The original ProgMate repository has not been modified.

## Port status

**Port status: Implementation in progress.**

The source tree has been imported (226 of 227 source blobs; the optional G431 SVD file was intentionally excluded). Initial F401-specific work is in place for CMSIS/startup/linker, clock setup, GPIO, UART, SWD timer and internal Flash.

**This is not yet a usable USB programmer firmware.** The F401 OTG FS backend is currently an explicit `USB_STATUS_UNSUPPORTED` placeholder. It does not touch the G431 PMA peripheral, but USB enumeration and CDC transfers are not implemented yet. Do not expect the PC to detect ProgMate over USB at this stage.

GitHub Actions cross-build passed FULL, BOOTLOADER and MAIN at commit `7d5121ab248720e6c73760247e68285b08cdcc4d` ([run #47413948657](https://github.com/shohanur00/ProgMate_V2.0-STM32F401RCT6/actions/runs/47413948657)). A follow-up CMSIS warning cleanup is on the branch and awaiting its own rerun. No hardware test has been performed.

## Target hardware

| Item | Target |
|---|---|
| MCU | STM32F401RCT6, Cortex-M4F |
| Flash / SRAM | 256 KiB / 64 KiB |
| External crystal | 25 MHz (user-reported; confirm on board) |
| Planned SYSCLK | 84 MHz |
| Planned USB clock | 48 MHz from PLLQ |
| Target interface | Bit-banged SWD |
| PC interface | USB OTG FS / CDC ACM (backend pending) |

### Clock calculation

For a 25 MHz HSE: PLLM=25, PLLN=336, PLLP=4, PLLQ=7. This gives a 1 MHz PLL input, 336 MHz VCO, 84 MHz SYSCLK/HCLK and 48 MHz PLLQ. APB1 is 42 MHz and APB2 is 84 MHz. The code has bounded oscillator/PLL waits and retains HSI as a fallback. This configuration is not yet measured on hardware.

## Initial pin assignment

| Function | Pin |
|---|---|
| USB D− / D+ | PA11 / PA12 (AF10) |
| Bootloader USART1 TX / RX | PA9 / PA10 (AF7) |
| Firmware logger USART1 TX | PA9 |
| On-board LED | PC13 |
| Target SWCLK / SWDIO | PB0 / PB1 |
| Programmer debug SWDIO / SWCLK | PA13 / PA14 (reserved) |

Verify the exact Black Pill revision, PC13 LED polarity/drive circuit and PB0/PB1 header access before hardware wiring.

## Internal Flash layout

The F401 has non-uniform sectors. The port uses complete erase sectors:

| Region | Address range | Size | Physical sectors |
|---|---|---:|---|
| Bootloader | 0x08000000–0x08003FFF | 16 KiB | 0 |
| Application | 0x08004000–0x0801FFFF | 112 KiB | 1–4 |
| Metadata reserve | 0x08020000–0x0803FFFF | 128 KiB | 5 |

Sector 5 is dedicated to metadata because erasing metadata erases the entire 128 KiB sector. There is no independently erasable app-data partition in this initial layout. The F401 Flash driver uses sector erase and byte programming; hardware verification remains pending.

## Build

Requires CMake, Ninja and GNU Arm Embedded (`arm-none-eabi-gcc`) in PATH.

```powershell
cmake --preset Release
cmake --build --preset Release
```

GitHub Actions also cross-builds FULL, BOOTLOADER and MAIN variants sequentially.

## Documentation

- [Porting analysis](docs/PORTING_ANALYSIS.md)
- [Port report](REPORT.md)
- [Changelog](CHANGELOG.md)
