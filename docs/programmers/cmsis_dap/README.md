# CMSIS-DAP v2 SWD probe

**Status: hardware validation pending.** The USB transport, descriptors and
build integration are implemented and compile for the v4.  A blind flash of an
early image enumerated as `04D8:FB01` with the product string
`Bus Pirate v4 CMSIS-DAP`; the final descriptor set, EP2 bulk command flow, SWD
electrical layer, timing, SWO and target operation are not yet verified.  Do
not treat any host command here as bench-tested.

**Applies to:** Bus Pirate **v4** only (`PIC24FJ256GB106`).  The v3 has no USB
device port; a v3 build with the feature switch stops with a compile-time
error.

This is the native CMSIS-DAP v2 personality for the v4: the Bus Pirate
enumerates as a vendor-class USB bulk device that OpenOCD and pyOCD drive with
their standard `cmsis-dap` driver.  It is a separate, opt-in image; the default
v4 CDC image and the AVRISP-MKII personality are unchanged.

## Build

The switch is `BP_ENABLE_CMSIS_DAP_SUPPORT`, default off.  The Makefile
variable selects it and gives the artifact a distinct name:

```
make -C Firmware BP_VERSION=V4 CMSIS_DAP=1
# -> Firmware/bpv4-cmsis-dap.hex
```

`bpv4-cmsis-dap.hex` is the dedicated probe image.  It boots directly as the
CMSIS-DAP device; there is no terminal or CDC serial port in this image.  To
return to the normal Bus Pirate, flash the default image:

```
make -C Firmware BP_VERSION=V4
# -> Firmware/bpv4.hex
```

The default v4 and v3 images do not compile the personality and are unchanged.
Forcing the switch on a v3 build fails with:

```
#error "The CMSIS-DAP v2 personality requires Bus Pirate v4 hardware."
```

The DAP core port (`dap_config.h`, `dap_core.*`, `dap_queue.*`) supplies
`dap_core_init()`/`dap_core_process()`; this image adds the USB personality and
request framing around that interface.

## USB identity

| Item | Value |
|---|---|
| VID:PID | `04D8:FB01` (Dangerous Prototypes VID; dedicated CMSIS-DAP PID) |
| Manufacturer string | `Dangerous Prototypes` |
| Product string | `Bus Pirate v4 CMSIS-DAP` |
| Serial string | `00000001` |
| `bcdUSB` / `bcdDevice` | `2.00` / `2.00` |
| Device class | `0x00` (class defined at the interface) |
| Interface | one vendor-specific interface, class `0xFF`, subclass/protocol `0`, string `CMSIS-DAP` |
| Endpoints | EP2 OUT `0x02` and EP2 IN `0x82`, bulk, 64-byte packets |
| Power | bus powered, 200 mA requested |
| DAP packet size | 64 bytes, reported by the DAP core through `DAP_Info` |

The VID is the Bus Pirate's existing registered VID.  `0xFB01` is the candidate
PID for this personality; the CDC image uses `0xFB00`.  Confirm the final PID
before release; no other PID is used by this build.

## Request framing

- One bulk OUT packet is one request.  A full 64-byte packet is a complete
  request; a shorter packet is also complete.  No ZLP terminator is required.
- The complete request is handed to `dap_core_process()`; the transport does
  not interpret CMSIS-DAP commands.
- The response is one bulk IN packet of up to 64 bytes.  A response that would
  exceed the DAP packet size is rejected with the single-byte error response
  `0xFF` instead of being fragmented.
- A truncated command is rejected with `0xFF` before the command handler runs.
- A bare ZLP with no request bytes is ignored, not dispatched.
- A USB bus reset or deconfiguration reloads the same DAP descriptors and
  re-enumerates as `04D8:FB01`.
- If the DAP core cannot start, the firmware releases the board and restores
  the default CDC device instead of leaving endpoint 2 unarmed.

## Wiring

The Bus Pirate v4 header pin numbers are the ones used in the AVRISP-MKII
wiring table.

| Bus Pirate signal | Header pin | Target signal | Required |
|---|---:|---|---|
| `CLK` | 2 | `SWCLK` | yes |
| `MOSI` | 1 | `SWDIO` | yes |
| `AUX` | 5 | `nRESET` | optional; recommended for reset control |
| `MISO` | 3 | `SWO` | optional; trace capture not yet validated |
| `GND` | 12 | `GND` | yes |
| `+3V3` | 10 | target `VREF` / 3.3 V reference | reference only |

- **Common ground is mandatory.**  All signals are 3.3 V; do not connect a
  5 V target signal to the header.
- `SWDIO` is push-pull and bidirectional; the DAP core switches the PIC24 pin
  direction for the SWD turnaround.  A small series resistor on `SWDIO` is
  optional and target-dependent.
- The Bus Pirate does **not** power the target.  `+3V3` is a reference only;
  power the target externally.
- `nRESET` is driven by the `AUX` pin when the DAP core implements the reset
  path.  `SWO` on `MISO` is the intended trace input; neither path is
  hardware-validated yet.

## OpenOCD

OpenOCD 0.12 or later is required for CMSIS-DAP v2 USB bulk support.  Select
the bulk backend explicitly so a CMSIS-DAP v1 HID probe cannot be chosen by
mistake:

```
openocd -f interface/cmsis-dap.cfg \
  -c "cmsis-dap backend usb_bulk" \
  -c "transport select swd" \
  -c "adapter speed 500" \
  -f target/stm32f1x.cfg
```

Start at 500 kHz.  `adapter speed` maps to the DAP core's clock delay; do not
raise it until the SWCLK pulse widths have been measured on the board.
`cmsis-dap backend auto` also works once the v2 identity is present, but the
explicit `usb_bulk` setting is the supported path for this image.

## pyOCD

```
pyocd list
pyocd commander -t stm32f103rc
pyocd flash -t stm32f103rc application.hex
pyocd gdbserver -t stm32f103rc
```

pyOCD's CMSIS-DAP v2 matcher uses the interface string `CMSIS-DAP`, which the
descriptor set now provides.  Choose the probe with `--uid` if more than one
CMSIS-DAP probe is attached.  The pyOCD path is not yet verified on hardware.

### Host drivers (not validated)

- **Linux:** grant the user access to `04d8:fb01` with a udev rule or run the
  host tool with the appropriate permissions.
- **Windows:** bind the vendor interface to WinUSB/libusb (for example with
  Zadig) before OpenOCD or pyOCD can open it.  A first-time binding may reset
  the device; the firmware re-enumerates the same DAP identity.

## What is still pending

- Final descriptor read-back (interface string, 200 mA) and EP2 bulk command
  flow on real hardware.  The first image enumerated correctly as `04D8:FB01`
  with the expected product string.
- SWD line reset, JTAG-to-SWD, IDCODE, DP/AP access, parity and turnaround.
- SWCLK timing at 500 kHz and above; no rate is verified.
- nRESET behaviour and SWO capture.
- OpenOCD and pyOCD on Windows and Linux, and GDB through either host.
- Multi-drop, dormant-to-SWD and the rest of the acceptance matrix in
  [`docs/dev/swd-cmsis-dap-investigation.md`](../../dev/swd-cmsis-dap-investigation.md).

Until those checks are recorded, this page describes the intended interface,
not a tested probe.

## Related docs

- [Build and test entry points](../../dev/swd-cmsis-dap-starter.md).
- [Complete build investigation and acceptance matrix](../../dev/swd-cmsis-dap-investigation.md).
- [USB core](../../core/usb.md) and the
  [AVRISP-MKII personality](../avrisp/README.md), whose re-enumeration and
  endpoint 2 handling this transport follows.
- [Flashing the firmware](../../dev/flashing.md).
- [Building the firmware](../../dev/building.md).
