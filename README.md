# ProgMate_V2.0 (STM32F401RCT6)

### Standalone STM32 Programmer

**Your Firmware. Any Target.**

ProgMate is a standalone STM32 programming device intended to upload firmware from a PC and program supported STM32 targets through SWD without requiring a PC during target programming.

This repository is the STM32F401RCT6 Black Pill port of the ProgMate firmware. The source project is maintained separately at [shohanur00/ProgMate](https://github.com/shohanur00/ProgMate), branch `usb_implement`. The original repository is not modified by this port.

> **Port status:** Analysis completed; MCU-specific implementation and validation are in progress. Do not treat this port as hardware-validated yet.

## Target hardware

| Item | Target |
|---|---|
| Main MCU | STM32F401RCT6 (LQFP64) |
| Core clock | 84 MHz (planned) |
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

The firmware is bare-metal C using register-level peripheral drivers, CMake, Ninja and GNU Arm Embedded. The intended port preserves the source USB core/CDC/command layers, SWD protocol/programming layers, target registry and package format. F401-specific implementations are required for clock, GPIO, UART, startup/linker, internal Flash and USB OTG FS.

Build presets are intended to retain:
- FULL firmware
- BOOTLOADER
- MAIN application

Build instructions and supported toolchain versions will be finalized after the F401 target files are integrated. The ARM GNU toolchain executables must be available in PATH.

## Important porting constraints

- F401 USB OTG FS uses FIFO-based endpoint hardware; the G431 PMA backend cannot be reused.
- F401 internal Flash uses non-uniform erase sectors (16 KiB × 4, 64 KiB × 1, 128 KiB × 1). The source G431 2 KiB page-based bootloader layout is not safe on F401 and must be redesigned before enabling bootloader erase/write.
- PC13 LED electrical polarity/drive circuit and exact board revision are not yet verified.
- Clock and USB operation must be measured and enumerated on physical hardware before being called verified.

## Documentation

- [Porting analysis](docs/PORTING_ANALYSIS.md)
- [Changelog](CHANGELOG.md)
- [Port report](REPORT.md)

## License

The source project currently states that its license is to be decided. This port does not add a new license.
