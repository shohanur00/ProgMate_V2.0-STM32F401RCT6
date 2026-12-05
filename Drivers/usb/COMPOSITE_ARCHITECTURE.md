# ProgMate USB Composite Architecture (STM32F401RCT6)

Status: **prototype integrated on `USB_SWD`; build and hardware validation are still pending.**

## 1. Interface and endpoint map

| Interface | Function | Endpoint(s) |
|---:|---|---|
| 0 | CDC ACM control | EP0 control |
| 1 | CDC ACM data | EP2 OUT `0x02`, EP2 IN `0x82` bulk |
| 2 | Vendor-defined HID | EP1 OUT `0x01`, EP1 IN `0x81` interrupt |
| 3 | MSC, SCSI transparent, BOT | EP3 OUT `0x03`, EP3 IN `0x83` bulk |

EP0 remains reserved for enumeration and control requests. The F401 OTG FS backend exposes endpoint numbers 0..3, so the three data functions share EP1, EP2 and EP3 without duplicate endpoint addresses.

**CDC compatibility trade-off:** CDC's interrupt notification endpoint was removed because EP1 IN is assigned to HID and the controller has no spare endpoint number. CDC bulk data and the existing COM command bridge remain in place, but Windows COM-port enumeration and line-state behavior must be verified on hardware. This change is not considered regression-tested yet.

## 2. Composite class and control routing

- `USB_Composite_t` fans lifecycle and endpoint events to CDC, MSC and HID child class drivers. It uses fixed storage and no dynamic allocation.
- `USB_DeviceApp` routes class requests by interface number: CDC 0, HID 2, MSC 3.
- Chapter 9 standard requests remain in `usb_control.c`; GET_INTERFACE and SET_INTERFACE accept all four interfaces.
- Configuration setup opens CDC, HID and MSC endpoints transactionally and rolls earlier classes back if a later class fails.
- The descriptor provider serves one four-interface configuration and the vendor-defined HID report descriptor.

## 3. HID report transport

The HID report descriptor defines fixed 64-byte vendor-defined Input and Output reports without a report ID. The application can use:

- `USB_DeviceApp_HIDReadReport()` to retrieve a completed host-to-device report from the main loop.
- `USB_DeviceApp_HIDSendReport()` to send a 64-byte device-to-host report.

USB completion callbacks only publish report state. They do not call SWD or target flash routines. HID reports are currently a raw transport; mapping them to the existing command dispatcher is a later application-layer task.

## 4. MSC and storage

- MSC BOT has CBW/CSW handling, READ(10), WRITE(10), GET_MAX_LUN, BOT reset and endpoint-clear recovery.
- The SCSI layer supports TEST UNIT READY, REQUEST SENSE, INQUIRY, MODE SENSE(6/10), START STOP UNIT, READ CAPACITY(10), READ(10) and WRITE(10).
- The current LUN is a **4 KiB writable RAM disk** (8 x 512-byte sectors). It is volatile and intended only for enumeration/protocol bring-up; it is not firmware storage and cannot retain files across reset.
- W25Q128 integration, filesystem/package access, package validation and safe handoff to the existing SWD programming path are not implemented in this phase.

## 5. Compatibility and validation status

- Existing CDC command bridge and SWD source modules were not modified by the composite integration.
- The composite descriptor length is 123 bytes and declares four interfaces.
- Endpoint assignment is unique across all interfaces.
- No firmware build, host SCSI test, Windows enumeration test or physical CDC/HID/MSC concurrency test has been run in this session.
- The branch must not be treated as hardware-verified until the existing CDC COM port and SWD workflow are retested alongside HID report exchange and MSC read/write.
