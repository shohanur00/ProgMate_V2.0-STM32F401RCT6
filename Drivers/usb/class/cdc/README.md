# USB CDC ACM

CDC ACM is the USB virtual COM-port transport used by the STM32F401RCT6 ProgMate firmware.

## Descriptor and class support

- `cdc_descriptors.c/.h` provides USB 2.0 full-speed device, configuration,
  IAD, CDC functional, endpoint and string descriptors.
- Configuration 1 exposes CDC control interface 0 and data interface 1.
- Notification IN endpoint: `0x81` (interrupt, 8-byte maximum packet).
- Data OUT endpoint: `0x02` (bulk, 64-byte maximum packet).
- Data IN endpoint: `0x82` (bulk, 64-byte maximum packet).
- The F401 OTG FS backend handles endpoint FIFO transfers and USB device events.
- VID/PID are supplied by `CDC_DescriptorIdentity_t`; use an assigned identity
  before distributing hardware or firmware.

The CDC transport carries the ProgMate command protocol over USB virtual COM.
