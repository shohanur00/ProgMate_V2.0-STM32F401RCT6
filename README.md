# ProgMate_V2.0 (STM32F401RCT6)

### Standalone STM32 Programmer

**Your Firmware. Any Target.**

ProgMate is a standalone STM32 programming device intended to upload firmware from a PC and program supported STM32 targets through SWD without requiring a PC during target programming.

This repository is the STM32F401RCT6 Black Pill port of the ProgMate firmware. The source project is maintained separately at [shohanur00/ProgMate](https://github.com/shohanur00/ProgMate), branch `usb_implement`. The original repository is not modified by this port.

> **Port status:** F401 BOOTLOADER, MAIN and FULL Release cross-builds plus FULL Debug pass; all 14 host regression suites pass. USB OTG FS backend and CDC command path are implemented in FIFO mode. Physical USB enumeration, clock measurement, SWD target programming and Flash update remain unverified on a Black Pill.

## Target hardware

| Item | Target |
|---|---|
| Main MCU | STM32F401RCT6 (LQFP64) |
| Core clock | 84 MHz (25 MHz HSE PLL configuration; hardware measurement pending) |
| External crystal | 25 MHz (user-reported; verify on board) |
| Internal Flash | 256 KiB |
| SRAM | 64 KiB |
| USB | USB OTG FS device, 48 MHz clock |
| Target interface | Bit-banged SWD |
| PC interface | USB CDC ACM |

## Initial pin assignment

| Function | Pin |
|---|---|
| USB D− / D+ | PA11 / PA12 |
| Boot UART1 TX / RX | PA9 / PA10 |
| On-board LED | PC13 |
| Target SWCLK / SWDIO | PB0 / PB1 |
| Programmer debug SWDIO / SWCLK | PA13 / PA14 |

PB0/PB1 are the target-facing SWD pins; PA13/PA14 remain reserved for debugging the programmer MCU. PC13 is reserved for the LED. Confirm the exact Black Pill revision, LED circuit/polarity and header accessibility before wiring.

## Architecture and build

The firmware is bare-metal C using register-level peripheral drivers, CMake, Ninja and GNU Arm Embedded. The intended port preserves the source USB core/CDC/command layers, SWD protocol/programming layers, target registry and package format. F401-specific implementations are present for clock, GPIO, UART, startup/linker, internal Flash and USB OTG FS.

Build presets are intended to retain:
- FULL firmware
- BOOTLOADER
- MAIN application

Build with CMake/Ninja and ARM GNU Embedded Toolchain. GitHub Actions builds all three targets: BOOTLOADER, MAIN and FULL. See REPORT.md for the latest verified memory usage and test status.

## Local build (Windows PowerShell)

Install CMake, Ninja and GNU Arm Embedded Toolchain, then make sure the compiler is on PATH:

```powershell
where.exe arm-none-eabi-gcc
where.exe arm-none-eabi-g++
cmake --preset Release
cmake --build --preset Release
```

The `Release` preset builds the standalone FULL image. Other presets include `Release-Bootloader` and `Release-Main`. If either compiler lookup returns no path, CMake cannot configure the cross-build until the GNU Arm toolchain's `bin` directory is added to PATH and VS Code is restarted.

## Important porting constraints

- F401 USB OTG FS uses FIFO-based endpoint hardware; the G431 PMA backend is not used by this target.
- F401 internal Flash uses non-uniform sectors (16 KiB × 4, 64 KiB × 1, 128 KiB × 1). The port now reserves sector 0 for bootloader, sectors 1–4 for the 112 KiB app, and sector 5 for metadata. The old independent 2 KiB app-data region is not retained.
- PC13 LED electrical polarity/drive circuit and exact board revision are not yet verified.
- USB VID/PID is a temporary reserved bench placeholder; replace it before distribution.
- USB package staging is limited to 40 KiB RAM until external storage/streaming is added.
- Clock and USB operation must be measured and enumerated on physical hardware before being called verified.

## Documentation

- [Porting analysis](docs/PORTING_ANALYSIS.md)
- [F401 Flash layout](docs/F401_FLASH_LAYOUT.md)
- [F401 USB OTG FS backend](docs/F401_USB_BACKEND.md)
- [Changelog](CHANGELOG.md)
- [Port report](REPORT.md)

## License

The source project currently states that its license is to be decided. This port does not add a new license.


## Hardware bring-up

See [docs/F401_HARDWARE_BRINGUP.md](docs/F401_HARDWARE_BRINGUP.md) before flashing a Black Pill. Use the FULL image for the first standalone USB test; MAIN is linked for the bootloader layout.
