# Port Report — ProgMate V2.0 (STM32F401RCT6)

## Current status

**Port implementation in progress; not hardware validated.**

### Source baseline and import
- Source: `shohanur00/ProgMate`
- Branch: `usb_implement`
- Audited commit: `7ae101583e69e9b223940a8aca4ac5021f63202b`
- Imported: 226/227 source blobs. The optional 2.5 MB `STM32G431.svd` file was excluded.
- Work is isolated on `port/stm32f401rct6`; original repository remains untouched.

### Implemented in the port branch
- Added official ST CMSIS device header, system header/source and startup for STM32F401xC.
- Added an F401 linker script for 256 KiB Flash / 64 KiB SRAM; selected it in CMake.
- Added the 25 MHz HSE → 84 MHz SYSCLK / 48 MHz PLLQ clock configuration with bounded waits and HSI fallback.
- Remapped board pins: PC13 LED, PB0/PB1 target SWD, PA9/PA10 USART1, PA11/PA12 OTG FS.
- Ported GPIO clock gating from AHB2ENR to AHB1ENR and removed the unavailable GPIOF mapping in favor of GPIOH.
- Ported UART and logger register access to F401 SR/DR semantics; UART DMA remains disabled.
- Changed SWD timer clock derivation to use the active clock tree.
- Replaced G431 2 KiB-page Flash handling with F401 sector erase and byte programming; DWT-based timeout guards account for long 128 KiB sector erase times.
- Defined sector-safe memory map: 16 KiB bootloader, 112 KiB application, dedicated 128 KiB metadata sector.
- Fixed final firmware chunk writes and inclusive application-range validation.
- Added a GitHub Actions cross-build workflow for FULL, BOOTLOADER and MAIN.

### Explicitly incomplete / blocked
- **USB OTG FS backend is a safe placeholder returning `USB_STATUS_UNSUPPORTED`.** The G431 PMA backend is excluded from the F401 build. No USB enumeration or CDC communication is implemented yet.
- F401 USB FIFO/RX status/endpoint interrupt state machine is pending.
- SWD timing needs target-hardware measurement.
- PC13 LED polarity and actual Black Pill schematic/revision are unverified.
- Bootloader Flash erase/program behavior has not been exercised on hardware.

### Verification
- GitHub Actions cross-build: **PASS** at commit `15914f4e0a854dc976eb9659aeadded074715def`, run [#47414433535](https://github.com/shohanur00/ProgMate_V2.0-STM32F401RCT6/actions/runs/47414433535). FULL, BOOTLOADER and MAIN all compiled and linked.
  - FULL: Flash 55,384 B / 256 KiB; RAM 6,992 B / 64 KiB.
  - BOOTLOADER: Flash 8,864 B / 16 KiB; RAM 4,152 B / 64 KiB.
  - MAIN: Flash 55,384 B / 112 KiB; RAM 6,992 B / 64 KiB.
  - Added a DWT cycle-counter timeout for Flash operations: 10 ms idle/program guard and 3 s sector-erase guard. The CMSIS vector-table macro guard is included in the passing build.
- Host tests on destination: not run yet.
- ELF/map size and sector-fit report: pending.
- USB enumeration: not tested; backend intentionally disabled.
- UART, SWD and LED: not tested on physical hardware.

No successful build or hardware result is claimed until CI logs and physical tests confirm it.
