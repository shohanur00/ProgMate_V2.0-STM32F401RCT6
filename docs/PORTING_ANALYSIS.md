# ProgMate V2.0 — STM32F401RCT6 Port Analysis and Status

## 1. Scope and source baseline

- Source repository: `shohanur00/ProgMate`
- Source branch: `usb_implement`
- Audited source commit: `7ae101583e69e9b223940a8aca4ac5021f63202b`
- Destination: `shohanur00/ProgMate_V2.0-STM32F401RCT6`
- Target board: STM32F401RCT6, LQFP64 Black Pill
- User-reported HSE crystal: 25 MHz (physical marking still needs confirmation)
- Build system: CMake + Ninja + GNU Arm Embedded; bare-metal/register-level C, no STM32 HAL
- All porting changes are restricted to the destination repository. The original repository has not been modified.

The port preserves the existing SWD protocol, target registry, package format, bootloader command protocol, portable USB core/control/device/endpoint layers, CDC ACM class and command framing wherever possible. MCU-specific startup, clock, GPIO, UART, timer, USB controller and internal Flash code are F401-specific.

## 2. F401 clock and startup implementation

Configured clock tree for the reported 25 MHz crystal:

| Clock | Configured frequency |
|---|---:|
| HSE | 25 MHz |
| PLL input (PLLM=25) | 1 MHz |
| PLL VCO (PLLN=336) | 336 MHz |
| SYSCLK/HCLK (PLLP=4) | 84 MHz |
| APB1 (prescaler 2) | 42 MHz |
| APB1 timer clock | 84 MHz |
| APB2 (prescaler 1) | 84 MHz |
| PLLQ USB clock (PLLQ=7) | 48 MHz |

Implementation notes:

- F401 voltage scale 2 and Flash latency are configured for 84 MHz operation.
- HSE/PLL waits are bounded; if HSE fails, the CPU clock can fall back to HSI-derived PLL, but USB initialization rejects a non-HSE-derived USB clock.
- MAIN can be entered from the bootloader while PLL is active. Clock setup now selects HSI and stops the old PLL before changing voltage scale or reconfiguring PLL.
- CMSIS `SystemInit` sets VTOR from the linked `g_pfnVectors` symbol. This automatically places the vector table at 0x08000000 for BOOTLOADER/FULL and 0x08004000 for MAIN.
- Physical HSE frequency and actual SYSCLK/USB clock measurements remain hardware checks.

## 3. Board pin map

| Function | F401 pin | Configuration |
|---|---|---|
| USB D− | PA11 | OTG_FS_DM, AF10 |
| USB D+ | PA12 | OTG_FS_DP, AF10 |
| Boot UART TX | PA9 | USART1_TX, AF7 |
| Boot UART RX | PA10 | USART1_RX, AF7 |
| Target SWCLK | PB0 | GPIO bit-banged |
| Target SWDIO | PB1 | GPIO bidirectional; pull-up |
| Programmer debug SWDIO | PA13 | Reserved |
| Programmer debug SWCLK | PA14 | Reserved |
| On-board LED | PC13 | Polarity/drive circuit not yet verified |

SWCLK is configured with an idle pull-down and SWDIO with a pull-up. The exact PCB revision, connector routing and pin accessibility still need physical confirmation.

## 4. Ported subsystems

### CMSIS, startup, linker and CMake

- STM32F401xC device/CMSIS header and system source added.
- F401 startup/vector table added.
- Linker memory regions: 256 KiB Flash and 64 KiB SRAM; no G431 CCM region.
- CMake selects F401 startup, CMSIS system source, linker script, clock, UART and bootloader Flash driver.
- BOOTLOADER, MAIN and FULL configurations are available.
- CI checks ARM ELF architecture, vector-table address for each image, and at least 4 KiB RAM remaining after .bss.

### Clock, GPIO, UART and timers

- GPIO clock gating uses F401 AHB1ENR.
- USART1/2/6 backend uses F401 SR/DR register semantics and correct APB clock selection; bootloader transport is USART1 PA9/PA10.
- TimeCore uses TIM2. The F401 SWD timer uses TIM5; the two timer users do not share an IRQ.
- SWD timer input clock is derived from the configured system clock; APB1 timer doubling is accounted for.
- Logger uses the MCU-specific UART HAL, not G4-only ISR/TDR register accesses.
- SWD PHY is routed to PB0/PB1. Its GPIO delay loop is not a calibrated clock source; measure actual SWCLK before selecting a production speed.

### USB OTG FS and CDC ACM

- New F401 OTG FS backend: `Drivers/usb/hal/stm32f4/usb_f401_otg_fs.c`.
- Uses the F401 OTG FS internal full-speed PHY and FIFO registers; it does not reuse the G431 PMA backend.
- Requires the 48 MHz PLLQ clock and configures PA11/PA12 AF10.
- EP0 control transfers, endpoint open/close, IN/OUT transfers, stalls, reset and suspend/resume handling are integrated with the existing USB HAL contract.
- CDC ACM descriptors expose notification EP1 IN and bulk EP2 OUT/IN.
- OTG FS has a shared RX FIFO0. All OUT data is drained from FIFO0; IN data uses endpoint-specific TX FIFOs.
- Class/vendor control requests with no data stage now schedule the required status packet in the opposite direction. This includes CDC SET_CONTROL_LINE_STATE.
- CDC serial string is generated from the F401 96-bit unique device ID.
- The current bench VID/PID is `0xFFFF:0x0001`, a temporary reserved placeholder; it must be replaced with a legitimately assigned VID/PID before distribution.
- USB hardware enumeration and sustained CDC traffic are not claimed until tested on a physical Black Pill.

### USB command application

The existing framed command protocol and command application are connected to CDC. The command application supports device information, target identification, package upload, program, verify, erase and target reset flows through the SWD target registry.

Current staging limit is 40 KiB in SRAM. This is enough for the smaller supported target images, but not for a full 256 KiB target image. Larger images require the planned external storage/streaming implementation; no external SPI Flash is assumed present on this board.

### SWD and target registry

- SWD protocol/memory/program code and package validation remain portable.
- G0 and F4 target flash drivers remain target-side drivers; they are not the F401 programmer's own internal Flash driver.
- The live target probe and USB command path use the target registry.
- Real DPIDR, memory read/write, erase/program/verify and SWCLK timing still require hardware validation.

### F401 internal Flash and bootloader

F401xC Flash geometry:

| Sector | Start | Size |
|---:|---:|---:|
| 0 | 0x08000000 | 16 KiB |
| 1 | 0x08004000 | 16 KiB |
| 2 | 0x08008000 | 16 KiB |
| 3 | 0x0800C000 | 16 KiB |
| 4 | 0x08010000 | 64 KiB |
| 5 | 0x08020000 | 128 KiB |

Sector-safe partition:

| Region | Start | Size | Sector ownership |
|---|---:|---:|---|
| Bootloader | 0x08000000 | 16 KiB | 0 |
| Main application | 0x08004000 | 112 KiB | 1–4 |
| Metadata | 0x08020000 | 128 KiB | 5 |

- Application erase/write is restricted to sectors 1–4.
- Metadata erase/write is restricted to sector 5.
- Bootloader sector 0 is protected from app/metadata operations.
- F401 sector erase uses SER/SNB/STRT; 32-bit program parallelism is used.
- Erase timeout allows margin above the datasheet maximum for 16/64/128 KiB sectors.
- Instruction/data Flash caches are reset after erase/program so readback, CRC and application fetch do not use stale cached lines.
- Bootloader handoff validates the application stack/reset vectors, disables old NVIC state, sets VTOR, and performs the final MSP/branch in terminal assembly.
- Actual Flash erase/program, power-failure recovery and bootloader update still require hardware testing.

## 5. Software verification

See `REPORT.md` and the repository GitHub Actions workflows for the latest exact commit and results.

Host regression suites cover CRC32, F401 Flash geometry/range guards, package reader, G0 target Flash/validation, storage, streaming programming, USB CDC class/descriptors, USB command parser/application/CDC bridge/SWD target, and USB control. Host tests validate software behavior; they do not emulate the F401 OTG peripheral.

The cross-build matrix builds BOOTLOADER, MAIN and FULL with the ARM GNU toolchain and checks:
- ARM ELF machine type
- `g_pfnVectors` address against the image origin
- at least 4 KiB SRAM remaining after .bss
- linker memory usage and ELF/map artifacts

Debug FULL is built in a separate CI job with the same vector-table and RAM-headroom checks; see `REPORT.md` for its latest result.

## 6. Hardware verification still required

1. Confirm 25 MHz crystal marking and measure SYSCLK/PLLQ-derived USB clock.
2. Flash FULL image for the first standalone USB test; MAIN is not a standalone image.
3. Verify Windows/Linux USB enumeration and CDC bulk OUT/IN traffic with a known-good data cable.
4. Confirm PC13 LED polarity/current and PB0/PB1 header routing.
5. Verify USART1 115200 8N1.
6. Read target DPIDR/IDCODE over PB0/PB1; then test target memory access and a controlled erase/program/verify.
7. Test bootloader update, metadata integrity and interrupted-power recovery.

No physical board validation has been performed in this software-only porting session. See `docs/F401_HARDWARE_BRINGUP.md` before the first bench test.

## 7. Baseline integrity

All implementation changes are in `shohanur00/ProgMate_V2.0-STM32F401RCT6`. The original `shohanur00/ProgMate` repository remains untouched.
