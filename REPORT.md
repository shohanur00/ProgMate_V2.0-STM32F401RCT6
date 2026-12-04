# ProgMate V2.0 — STM32F401RCT6 Port Report

## Current status

**F401 software port builds successfully for BOOTLOADER, MAIN and FULL. Host tests pass. Hardware validation remains outstanding.**

### Repository boundary

- Destination: `shohanur00/ProgMate_V2.0-STM32F401RCT6`
- Source baseline imported from `shohanur00/ProgMate` commit `7ae101583e69e9b223940a8aca4ac5021f63202b`.
- The original `shohanur00/ProgMate` repository has not been modified.

### F401 implementation

- CMSIS F401xC device header, system source and startup vector.
- 256 KiB Flash / 64 KiB SRAM linker script.
- Clock setup for 25 MHz HSE: PLLM=25, PLLN=336, PLLP=4, PLLQ=7; SYSCLK=84 MHz; APB1=42 MHz; APB2=84 MHz; USB PLLQ=48 MHz.
- USB clock readiness rejects HSI fallback and validates the complete HSE PLL configuration.
- F401 GPIO AHB1 clock mapping, USART1/2/6 register backend and TimeCore TIM2.
- Target-facing SWD pins PB0/PB1; SWD timer TIM5; PA13/PA14 reserved for programmer debug.
- PC13 onboard LED mapping.
- F401 sector-based Flash erase/program driver with explicit app and metadata range protection.
- USB OTG FS device backend using the internal full-speed PHY and FIFO mode, no DMA; USB core and CDC ACM class remain portable.
- Firmware startup no longer runs blocking SWD test programming or forces a reset before USB initialization.

### Internal Flash partition

| Region | Address | Size |
|---|---:|---:|
| Bootloader, sector 0 | 0x08000000 | 16 KiB |
| Application, sectors 1–4 | 0x08004000 | 112 KiB |
| Metadata, sector 5 | 0x08020000 | 128 KiB |

The independent 2 KiB application-data region from the G431 layout is not retained. Application data must use external storage or a separately designed sector-safe journal.

## Automated verification

<badge color="success">All three ARM cross-builds passed</badge>

GitHub Actions run [47416617269](https://github.com/shohanur00/ProgMate_V2.0-STM32F401RCT6/actions/runs/47416617269) built all three targets with ARM GNU Toolchain:

| Target | Flash used | Flash available | RAM used | RAM available |
|---|---:|---:|---:|---:|
| BOOTLOADER | 9,212 B | 16 KiB | 4,152 B | 64 KiB |
| MAIN | 16,184 B | 112 KiB | 5,848 B | 64 KiB |
| FULL | 16,184 B | 256 KiB | 5,848 B | 64 KiB |

Host tests passed in [run 47417449499](https://github.com/shohanur00/ProgMate_V2.0-STM32F401RCT6/actions/runs/47417449499):
- F401 Flash sector boundary and erase-range protection.
- USB CDC device/configuration/string descriptor structure and endpoint assignments.

## Hardware verification still required

These checks cannot be honestly marked PASS without the physical Black Pill and a USB host:
- Measure SYSCLK/APB clocks and confirm the board actually has a 25 MHz HSE crystal.
- Confirm USB D+/D− wiring and enumerate as a CDC ACM device on Windows.
- Verify SET_ADDRESS, GET_DESCRIPTOR, SET_CONFIGURATION, CDC line coding and sustained bulk IN/OUT traffic.
- Confirm PA9/PA10 UART operation and PC13 LED polarity.
- Connect an SWD target to PB0/PB1; validate line reset, DPIDR, read/write, erase, program and verify.
- Exercise F401 internal Flash erase/program on hardware, including power interruption and metadata retention.
- Confirm board revision, connector pin availability and electrical levels.

## Known limitations / safety

- USB VID/PID defaults are bench-test placeholders; do not distribute a product using an unassigned VID/PID.
- USB backend is cross-compiled but not hardware-enumeration validated.
- Bootloader Flash sector layout and metadata isolation are host-tested and cross-built, but actual erase/program operations are not board-tested.
- No binary from this port should be treated as production-ready until the hardware verification list is completed.
