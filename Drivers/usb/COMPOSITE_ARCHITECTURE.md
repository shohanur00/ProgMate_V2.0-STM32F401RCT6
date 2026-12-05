# ProgMate USB Composite Architecture (STM32F401RCT6)

Status: architecture proposal; no USB runtime behavior is changed by this document.

## 1. Compatibility requirements

- Keep the existing CDC ACM interface and its COM-port command protocol working.
- Keep the existing USB device lifecycle, SWD core, target drivers, and programming flow independent of USB class details.
- Do not change the USB VID/PID as part of class integration. The current 0xFFFF/0x0001 values are bench-test placeholders, not production identifiers.
- Add new interfaces incrementally. Do not enable an incomplete class in the configuration descriptor.

## 2. Existing implementation (USB_SWD)

- `USB_DeviceConfig_t` currently accepts one `class_driver` and one `class_context`.
- `USB_DeviceApp_Init()` composes one F401 OTG FS device, one CDC ACM class, one descriptor provider, and the CDC command bridge.
- The configuration descriptor currently exposes two interfaces: CDC control interface 0 and CDC data interface 1.
- Current CDC endpoint allocation is EP1 IN (interrupt notification), EP2 OUT (bulk data), and EP2 IN (bulk data).
- The F401 OTG FS backend defines `USB_F401_EP_COUNT = 4`, so endpoint numbers available to the device stack are 0 through 3. EP0 is reserved for control.
- The current command parser/dispatcher is in the application layer. It should be shared by future transports; SWD operations must not be called directly from USB class callbacks/ISR context.

## 3. Target composite layout

The intended USB configuration has three functions:

| Function | Interface(s) | Purpose |
|---|---:|---|
| CDC ACM | 0, 1 | Existing COM9 diagnostics and command protocol |
| HID | 2 | Driverless host-side control/report transport |
| MSC BOT | 3 | Firmware package file transfer to device storage |

All functions share one USB device descriptor, one configuration descriptor, and the same device identity/serial number. Each interface must have its own class-specific descriptors and interface string where applicable.

### Endpoint constraint — resolve before coding

The F401 backend currently supports endpoint numbers 0..3. CDC already consumes EP1 IN and EP2 IN/OUT. That leaves only EP3, which is not enough for an independent HID interrupt-IN endpoint plus the MSC bulk-IN and bulk-OUT pair.

Therefore, the full CDC + HID + MSC layout cannot simply be appended to the existing descriptors. The endpoint plan must be revised deliberately. Candidate plan to evaluate:
- retain CDC bulk IN/OUT on EP2;
- omit or redesign the CDC interrupt notification endpoint only if the CDC class implementation and Windows host behavior are verified to tolerate it;
- allocate EP1 IN to HID interrupt reports;
- allocate EP3 IN/OUT to MSC bulk transfers.

This candidate changes CDC notification behavior and must not be applied without class-driver changes and hardware/Windows regression testing. Do not assign the same endpoint address to two interfaces.

## 4. Required stack changes

### A. Composite class multiplexer
Introduce a composite class driver that owns an ordered array of child class drivers and contexts. It must:
- call each child init/deinit exactly once;
- fan out bus reset, suspend, resume, and endpoint completion events safely;
- route endpoint events only to the child that owns the endpoint;
- propagate errors without hiding a child failure;
- avoid dynamic allocation.

Keep the existing single-class API working for CDC-only builds. A composite wrapper should be opt-in from `USB_DeviceApp_Init()`.

### B. Interface-aware control request routing
Current device configuration has one setup/control callback context, which is insufficient for multiple classes. Add a composite request router:
- standard Chapter 9 requests remain in `usb_control.c`;
- class requests are dispatched by `wIndex` interface number;
- HID requests route to HID interface 2;
- MSC BOT class requests route to MSC interface 3;
- CDC requests route to CDC control interface 0;
- validate interface number and recipient before dispatch.

The same routing rule must apply to control IN prepare, control OUT prepare, and control OUT completion callbacks.

### C. Unified descriptors
Replace the CDC-only configuration descriptor provider with a composite descriptor provider that emits:
- device descriptor with composite/IAD-compatible device class values;
- configuration descriptor with correct total length and interface count;
- CDC IAD + CDC control/data interfaces;
- HID interface descriptor and HID report descriptor;
- MSC interface descriptor (SCSI transparent command set, BOT protocol);
- unique endpoint descriptors and correct packet sizes;
- existing manufacturer/product/serial strings.

Do not change the current `ProgMate` manufacturer/product strings or unique serial generation.

### D. HID transport
Implement a small fixed report protocol (report ID, opcode, payload length, payload, sequence/status). Queue OUT/IN reports and process commands from the main loop. No SWD operation or blocking target flash operation may execute inside USB IRQ callbacks.

### E. MSC transport and storage
Implement Bulk-Only Transport (CBW/CSW), SCSI command handling (INQUIRY, TEST UNIT READY, REQUEST SENSE, READ CAPACITY, READ(10), WRITE(10), MODE SENSE(6/10), START STOP UNIT), and strict bounds checking.
- Use the existing storage abstraction rather than embedding a flash driver in the USB class.
- A RAM-backed LUN is suitable for protocol bring-up only and is not persistent across reset.
- For the intended firmware-drop workflow, connect and validate the external W25Q128 storage backend first. Do not expose MSC until the storage backend is ready and write/flush semantics are defined.
- Protect firmware package files from concurrent modification while the programmer is validating/programming them.

### F. Application integration
Keep a single application command dispatcher and add transport adapters:
- CDC adapter continues to use the existing framed command protocol.
- HID adapter maps HID reports to the same dispatcher.
- MSC is a file-transfer interface, not a second SWD command path. A completed package is validated by the existing package reader before any target operation.
- Continue polling class queues from `USB_DeviceApp_Poll()`; keep ISR callbacks limited to copying data and publishing completion flags.

## 5. Safe implementation phases

1. Add host tests for composite event fan-out, interface routing, descriptor lengths, endpoint uniqueness, and malformed requests. No descriptor change yet.
2. Implement composite class multiplexer and interface-aware control router while keeping the active configuration CDC-only. Verify existing CDC tests and hardware behavior.
3. Add HID descriptors/class on a verified endpoint plan. Test enumeration, report exchange, reset/reconnect, and CDC simultaneously.
4. Add MSC BOT + SCSI over a RAM test LUN. Test host enumeration and read/write conformance without exposing production firmware storage.
5. Integrate W25Q128 storage, file/package validation, and safe handoff to the existing SWD programming pipeline.
6. Enable all interfaces in the production configuration only after full CDC/HID/MSC + SWD regression testing.

## 6. Acceptance criteria

- Windows enumerates one ProgMate composite device with CDC, HID, and MSC child interfaces.
- CDC retains its COM port and existing command/log behavior.
- HID exchanges reports reliably while CDC traffic is active.
- MSC passes basic SCSI read/write tests; firmware files survive power cycle when backed by W25Q128.
- USB reset, suspend/resume, unplug/replug, and failed transfers do not leave endpoints or class state stuck.
- SWD target detection, erase, program, and verify results are unchanged.
- No USB ISR callback invokes SWD programming or performs long storage operations.

## 7. Current implementation decision

This commit documents the architecture only. The current CDC-only descriptor and class binding are intentionally unchanged. Enabling a composite descriptor before the multiplexer, control routing, endpoint plan, HID class, and MSC storage backend exist would risk breaking the working COM9 interface and SWD workflow.
