# USB Device Driver

The USB stack is split into a portable device core, USB class drivers, and
controller-specific backends.

## STM32F401 USB OTG FS implementation

- `hal/stm32f4/usb_f401_otg_fs.c` implements the F401 OTG FS full-speed device controller using endpoint FIFOs.
- USB_DM/USB_DP use PA11/PA12 (AF10); the USB clock must be 48 MHz from PLLQ.
- `usb_device_app.c` composes the F401 backend, USB Chapter 9 core, CDC ACM descriptors/class and ProgMate command protocol.

## CDC ACM host interface

The device exposes:
- CDC control interface 0 (Communications class / ACM subclass).
- CDC data interface 1.
- Bulk OUT endpoint `0x02` and bulk IN endpoint `0x82`, 64-byte packets.
- SET_LINE_CODING, GET_LINE_CODING and SET_CONTROL_LINE_STATE requests.
- The ProgMate framed command protocol over the virtual COM port.

The command protocol currently implements INFO and TARGET_INFO. Target
programming commands remain unimplemented in the USB command dispatcher.

## USB identity warning

The current bench-test fallback uses VID `0xFFFF` / PID `0x0001`.
VID `0xFFFF` is reserved for testing and is not a production identity.
Set `PROGMATE_USB_VID` and `PROGMATE_USB_PID` to legitimately assigned
values before distributing hardware or firmware.

## Validation status

The backend and CDC integration are committed, but have not yet been compiled
with the user's local ARM toolchain or validated on a physical STM32F401RCT6 board.
Do not treat Windows enumeration or COM-port operation as confirmed until
hardware testing succeeds.


## STM32F401RCT6 USB OTG FS backend

- `hal/stm32f4/usb_f401_otg_fs.c` uses the F401 OTG FS internal full-speed PHY and endpoint FIFOs; it uses endpoint FIFOs for packet transfer.
- USB DM/DP are PA11/PA12 (AF10), with PLLQ required to be exactly 48 MHz.
- RX data for every OUT endpoint is read from the shared OTG RX FIFO0; IN data uses endpoint-specific TX FIFOs.
- The device exposes CDC ACM interfaces with notification EP1 IN and bulk EP2 OUT/IN.
- F401 BOOTLOADER, MAIN and FULL cross-builds are run in GitHub Actions. Host regression tests are separate.
- Physical enumeration and sustained traffic still require the actual Black Pill board and a known-good USB data cable.
