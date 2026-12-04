# Port Report — ProgMate_V2.0 (STM32F401RCT6)

## Current status

**Analysis/documentation stage. Firmware port not yet complete.**

### Source baseline
- Repository: shohanur00/ProgMate
- Branch: usb_implement
- Commit: 7ae101583e69e9b223940a8aca4ac5021f63202b

### Completed
- Verified the destination repository and its main branch.
- Inspected the source repository tree and key CMake, clock, GPIO, UART, USB, SWD, startup, linker and bootloader configuration files.
- Added docs/PORTING_ANALYSIS.md.
- Added the F401 port README and this initial report.
- Defined an initial pin plan: USB PA11/PA12; USART1 PA9/PA10; LED PC13; target SWCLK/SWDIO PB0/PB1; debugger PA13/PA14.

### Critical findings
1. The source clock setup is G431-specific (8 MHz HSE bypass and 170 MHz).
2. The source USB hardware backend is G431 PMA-based; F401 requires an OTG FS FIFO backend.
3. GPIO clock enable and UART register handling are family-specific.
4. The source bootloader assumes 2 KiB erase pages, but F401 has 16/64/128 KiB sectors. The existing metadata/app-data addresses share a sector with the application and cannot be erased independently.
5. SWD bit-bang timing must be recalibrated from the source 170 MHz CPU clock to the planned 84 MHz.

### Verification
- Firmware build: NOT RUN.
- Host tests: NOT RUN in this destination repository.
- ELF/map memory report: NOT AVAILABLE.
- USB PC enumeration: NOT VERIFIED.
- UART/SWD/LED hardware: NOT VERIFIED.

No build, test or hardware success is claimed in this report. Update this report only with actual logs/results after each verification step.
