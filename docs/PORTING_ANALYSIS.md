# ProgMate_V2.0 (STM32F401RCT6) — Porting Analysis

## Implementation status (port branch)

Source import is complete for 226/227 blobs (the optional G431 SVD file is excluded). The F401 CMSIS/startup/linker, clock, GPIO, UART/logger, SWD timer and internal Flash adaptations have been started and committed on `port/stm32f401rct6`.

The F401 Flash map is now sector-safe: sector 0 (16 KiB) bootloader, sectors 1–4 (112 KiB) application, sector 5 (128 KiB) dedicated to metadata. There is no separate app-data region in this initial layout.

The USB backend is deliberately a placeholder returning `USB_STATUS_UNSUPPORTED`; the G431 PMA backend is excluded from the F401 build. OTG FS FIFO, RX status, endpoint and IRQ handling remain a release blocker. GitHub Actions cross-build passed FULL, BOOTLOADER and MAIN at `15914f4e0a854dc976eb9659aeadded074715def`; see [REPORT.md](../REPORT.md) for memory usage. The F401 Flash driver now uses DWT-based timeouts (10 ms for idle/program, 3 s for sector erase). No USB enumeration or hardware test is claimed. See [REPORT.md](../REPORT.md).

## 1. Scope and baseline

- Source: shohanur00/ProgMate, branch usb_implement
- Audited baseline: 7ae101583e69e9b223940a8aca4ac5021f63202b
- Target: STM32F401RCT6, LQFP64 Black Pill
- User-reported external crystal: 25 MHz
- Build: CMake + Ninja + GNU Arm Embedded, bare-metal/register-level C (not STM32 HAL)
- Preserve the existing USB CDC command protocol, SWD programming stack, bootloader, target registry, package format, and host tests. Only MCU/board-dependent code and necessary memory layout may change.
- Original repository is source-only and must remain untouched.

## 2. MCU and clock design

F401RCT6 provides Cortex-M4F up to 84 MHz, 256 KiB Flash, 64 KiB SRAM, and USB OTG Full-Speed with integrated PHY. G431 CMSIS/device headers, startup, IRQ table, linker script and peripheral register code cannot be reused as-is.

Candidate PLL for the stated 25 MHz HSE:
- PLLM=25, PLLN=336, PLLP=4, PLLQ=7
- PLL input=1 MHz; VCO=336 MHz
- SYSCLK/HCLK=84 MHz; USB clock=48 MHz
- APB1=42 MHz (prescaler 2); APB2=84 MHz (prescaler 1)

This is a design calculation, not yet a verified build or hardware measurement. Configure voltage scaling and Flash wait states for supply voltage per RM0368. Add bounded HSE/PLL startup timeouts and a safe failure path. Confirm the physical board really has a 25 MHz crystal.

## 3. Initial pin plan

| Function | Pin | Notes |
|---|---|---|
| USB OTG FS D− | PA11 | OTG_FS_DM, AF10 |
| USB OTG FS D+ | PA12 | OTG_FS_DP, AF10 |
| Boot UART1 TX | PA9 | USART1_TX, AF7 |
| Boot UART1 RX | PA10 | USART1_RX, AF7 |
| On-board LED | PC13 | User requested; polarity/drive circuit unverified |
| Target SWCLK | PB0 | Selected candidate GPIO |
| Target SWDIO | PB1 | Selected candidate GPIO, bidirectional |
| Programmer debug SWDIO | PA13 | Reserve for debugger |
| Programmer debug SWCLK | PA14 | Reserve for debugger |

PA13/PA14 are the programmer MCU's debug port. PB0/PB1 are the independent target-facing SWD signals. PC13 is reserved for LED and must no longer be used as target SWCLK. Confirm PB0/PB1 header accessibility and no board-revision-specific conflicts before wiring.

PC13 has limited drive capability. Do not assume it can directly drive the LED; verify the board's resistor/transistor arrangement and active level before implementing polarity.

## 4. Source audit and required adaptations

### Device, CMSIS, startup, linker, CMake
The source uses G431-specific CMSIS headers, system file, startup assembly, linker script, CMake target metadata and device compile definitions. Replace these with official STM32F401xC-compatible CMSIS/device support, F401 startup/vector table, and linker layout for 256 KiB Flash / 64 KiB SRAM. Remove G431 CCM memory references. Update CMake target, startup source, linker dependency, preprocessor symbols and objcopy build path. Retain FULL, BOOTLOADER and MAIN build variants but recalculate every region.

### Clock tree
Drivers/systemclock/systemclock.c is hard-coded for G431 HSE bypass at 8 MHz, 170 MHz SYSCLK, G431 boost/Flash latency, and HSI48+CRS USB clock. F401 requires its own RCC/PWR/FLASH configuration and PLLQ-derived 48 MHz USB clock. Do not carry over HSI48/CRS. Update SystemCoreClock and all frequency consumers. SWD timer input is currently hard-coded to 170 MHz.

### GPIO and board
GPIO HAL enables G431 GPIO clocks through AHB2ENR; F401 GPIO clocks use AHB1ENR. Update the HAL register implementation and verify all referenced ports exist. Current board configuration maps LED=PA0, target SWCLK=PC13, target SWDIO=PC14, logger USART3 TX=PB9, USB=PA11/PA12. F401 mapping must use PC13 LED, PB0/PB1 target SWD and USART1 PA9/PA10. Update the logical GPIO init table and both bootloader/firmware maps, not only the board macros.

### UART and bootloader transport
Current boot transport uses USART3 PB9/PB11. The UART HAL contains family-specific clock/register access. Port to USART1 PA9/PA10, APB2 clocking, F401 status/data register semantics, IRQ vector and NVIC configuration. RX ring-buffer and interrupt behavior must remain. DMA is disabled in the current bootloader; preserve that unless needed. F401 DMA uses stream/channel mapping, not G4 DMAMUX.

### USB controller (major port)
Portable layers include USB core/control/device/endpoint, CDC ACM/descriptors, command framing, CDC bridge and command application. Host tests cover several of these layers. The current G431 backend uses the G4 USB peripheral/PMA model. F401 uses USB OTG FS with endpoint/FIFO registers and a different interrupt/status model. Implement a new F401 OTG FS backend against the existing usb_hal.h contract; preserve portable class/core/application APIs.

Verify OTG_FS clock and 48 MHz source, global/endpoint IRQs, RX/TX FIFO sizing, EP0 setup/data/status/stall behavior, CDC bulk and notification endpoints, reset/suspend/resume, and the board connector/pull-up circuit. PA11/PA12 AF configuration alone does not make USB work. Host tests cannot prove real enumeration; Windows/Linux enumeration and sustained CDC transfers are mandatory hardware tests.

### SWD programmer
The SWD protocol, memory, target validation, package reader and target flash registry are mostly independent of the programmer MCU. The bit-banged PHY directly accesses GPIO registers and board macros; port it to PB0/PB1 and F401 GPIO. SWD delay is NOP-loop based and must be retuned/measured at 84 MHz (source was 170 MHz). Existing STM32G0/F4 target flash drivers describe devices programmed by ProgMate; they are not the programmer MCU's own internal Flash driver and must remain.

### Internal Flash and bootloader partition — release blocker
G431 bootloader assumes uniform 2 KiB pages. F401RCT6 Flash is sector-based and non-uniform: sectors 0–3 are 16 KiB each, sector 4 is 64 KiB, sector 5 is 128 KiB.

Current layout:
- Bootloader: 0x08000000, 16 KiB
- Application: 0x08004000, 108 KiB
- Metadata: 0x0801F000, 2 KiB
- App data: 0x0801F800, 2 KiB

On F401, metadata and app data lie inside the same 64 KiB sector (sector 4), and the application also occupies that sector. Erasing a sector cannot preserve adjacent 2 KiB areas. Existing page erase assumptions would corrupt app/metadata. Before porting bootloader erase/write, define a sector-safe partition and update linker, app size, metadata placement, erase validation, update flow and tests together. Do not pretend F401 supports independent 2 KiB erase. Reserve complete sectors or use a properly designed external storage strategy. This must be resolved before enabling bootloader flash operations.

### Timers and interrupts
Audit TimeCore and SWD timer selection, timer clocks (including APB prescaler timer-clock doubling), IRQ names and vector conflicts. Source has a TIM6-based SWD timer and a configurable TimeCore timer HAL; ensure both do not own the same TIM6 vector.

### Memory
F401 has 64 KiB SRAM versus source G431's 32 KiB SRAM plus 10 KiB CCM. Remove CCM sections and validate heap/stack. Measure text, rodata, data, bss, stack/heap from final ELF/map; do not estimate.

## 5. Verification plan

Preserve/run all host suites: CRC32, package reader, STM32G0 flash/target, storage, stream programming, USB CDC class/descriptors/control/command/app/bridge/SWD target. Add host tests for F401 sector selection, partition invariants and erase-range validation.

Build matrix: Release FULL, Release BOOTLOADER, Release MAIN, and Debug FULL. Review ELF architecture, vector placement, linker map, memory use, and ensure no G431 header/register/IRQ/startup/linker references remain in F401 build.

Hardware verification: measure 84 MHz SYSCLK and 48 MHz USB clock; enumerate USB CDC; test repeated control/bulk transfers; test USART1 115200 8N1; verify SWD IDCODE/read/write/erase/program/verify over PB0/PB1; verify PC13 LED polarity/current; test bootloader update and metadata integrity under power interruption.

## 6. Unresolved board facts

Exact Black Pill PCB revision/schematic, PC13 LED polarity and drive circuit, physical crystal marking, USB connector routing/series resistors/pull-up circuit, and PB0/PB1 header availability are not yet verified. Product listing images are not an authoritative schematic. Keep these as hardware validation items.

## 7. Port order

1. Freeze analysis against the source baseline above.
2. Add F401 CMSIS/device/startup/linker/CMake target.
3. Implement 25 MHz HSE → 84 MHz SYSCLK / 48 MHz USB, GPIO, USART and timer adaptations.
4. Implement F401 OTG FS backend without changing USB class/core/command APIs.
5. Move target SWD to PB0/PB1 and LED to PC13.
6. Resolve sector-safe bootloader Flash partition before enabling erase/write.
7. Run host tests, all build variants, map/memory review and diff review.
8. Complete hardware validation before claiming USB detection or target programming success.

## 8. Baseline integrity

All port changes belong in ProgMate_V2.0-STM32F401RCT6. Do not modify shohanur00/ProgMate.
