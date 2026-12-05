# CMSIS-DAP v2 SWD probe

**Status: entry/exit, command surface, host discovery, idle exit, wire
sequences and an RP2040 multi-drop target bench-validated; SWO and GDB
sessions pending.**  On a v4 (image `6c263e88`): normal CDC boot, `BBIO1`,
entry `0x0A` re-enumerates as `04D8:FB01`, the 120 s startup timeout restores
CDC and `BBIO1`, and `0x0F` returns to the terminal.  Over WinUSB/pyusb the
no-target battery passes, including the vendor exit (`8000` reply, CDC
restored), an exact 64-byte request and malformed-request rejection.  A
request followed by idle exits after the five-minute budget (measured 295 s)
and restores CDC.  The AVRISP-MKII `0x08` entry still enumerates `03EB:2104`.
A 1 MHz clock request measured **357-370 kHz** on the OWON scope; the sweep is
500 k-250 k, 250 k-156.25 k and 100 k-71.43 k.  A full 255-bit 0xAA burst has
exactly 255 clocks, LSB-first bits and 0/3.5 V levels.  The wire sequences are
captured: line reset 56-high, JTAG-to-SWD `0xE79E`, dormant `0xE3BC`, and
TARGETSEL with parity.  `ResetTarget` takes 20.4 ms (10 ms low + 10 ms settle);
the scope captures a 10.01 ms low pulse and 3.44 V high on AUX.  pyOCD 0.46.1
and OpenOCD 0.12.0 both discover the probe.

On a Dollatek RP2040 in BOOTSEL mode (USB-powered, GND/SWCLK/SWDIO only),
OpenOCD and pyOCD attach over multidrop SWD: both Cortex-M0+ cores, halt and
resume, SRAM read/write, a hardware breakpoint, SYSRESETREQ and flash
erase/program/read all pass.  The written MicroPython image enumerated as
`2E8A:0005` on COM4 and its REPL answered `RP2040-USB-OK 42`.  SWO is not
exposed on that board, and OpenOCD's flash probe does not recognize its QSPI
ID (`0x00184068`); pyOCD and OpenOCD dev head programming work.  The final
idle value and a GDB session remain open.

**Applies to:** Bus Pirate **v4** only (`PIC24FJ256GB106`).  The v3 has no USB
device port; a v3 build with the feature switch stops with a compile-time
error.

This is the native CMSIS-DAP v2 personality for the v4.  It is part of the
default v4 image and is entered at runtime, like AVRISP-MKII: from `BBIO1` with
byte `0x0A` the CDC device detaches, the v4 enumerates as a vendor-class USB
bulk device that OpenOCD and pyOCD drive with their standard `cmsis-dap`
driver, and the CDC device is restored when the personality ends.  It is not a
separate image and has no terminal mode.

## Build

The personality is in the default v4 image; there is no build switch and no
separate hex:

```
make -C Firmware BP_VERSION=V4
# -> Firmware/bpv4.hex
```

Flash it with [the normal procedure](../../dev/flashing.md).  The v3 has no USB
device port; forcing the feature on a v3 build stops with:

```
#error "The CMSIS-DAP v2 personality requires Bus Pirate v4 hardware."
```

## Enter and leave

1. Open the normal CDC port and reach `BBIO1` with 20 × `0x00`; the reply is
   `BBIO1`.
2. Send byte `0x0A`.  The CDC port disappears and the v4 enumerates as
   `04D8:FB01`.
3. Start OpenOCD or pyOCD.  The startup budget is 120 seconds to the first
   complete request.
4. The personality ends on:
   - the provisional five-minute idle budget after the last request,
   - an interface deconfiguration,
   - a board reset,
   - the vendor command `[0x80, 0x00]`.

A USB bus reset re-enumerates the same DAP identity and the personality
continues; it does not return to CDC.

On the way out it releases the SWD pins, restores CDC and returns to `BBIO1`.
Send `0x0F` from `BBIO1` for the terminal.  Empty packets (ZLPs) extend
neither budget.  The idle value is provisional and is a bench-test item.

```python
import serial

ser = serial.Serial("COM6", 115200, timeout=0.2)
for _ in range(20):
    ser.write(b"\x00")
print(ser.read(5))          # BBIO1
ser.write(b"\x0a")          # enter CMSIS-DAP; CDC disappears
ser.close()
```

The DAP core port (`dap_config.h`, `dap_core.*`, `dap_queue.*`) supplies
`dap_core_init()`/`dap_core_process()`; the default image adds the USB
personality and request framing around that interface.

## USB identity

| Item | Value |
|---|---|
| VID:PID | `04D8:FB01` (Dangerous Prototypes VID; candidate CMSIS-DAP PID) |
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

OpenOCD 0.12.0 auto-detects the CMSIS-DAPv2 bulk interface; no backend
override is needed.  The `cmsis-dap backend usb_bulk` command is only in newer
OpenOCD versions, so it is not used in the 0.12 command below:

```
openocd -f interface/cmsis-dap.cfg \
  -c "transport select swd" \
  -c "adapter speed 1000" \
  -f target/stm32f1x.cfg
```

Start with `adapter speed 1000` (about 357 kHz measured) or `500` (about
250 kHz).  The requested `adapter speed` is not the actual SWCLK rate; see the
clock sweep in [the test battery](../../dev/swd-test-battery.md).

The discovery-only command is:

```
openocd -f interface/cmsis-dap.cfg -c "transport select swd" \
  -c "adapter speed 1000" -c "init" -c "shutdown"
```

It reports `Using CMSIS-DAPv2`, `Atomic commands supported`, `FW Version =
2.1.0`, serial `00000001` and `Interface ready`; the no-target warning is
expected.  Do not raise the speed until the SWCLK pulse widths are measured on
the board.

## pyOCD

```
pyocd list
pyocd commander -t stm32f103rc
pyocd flash -t stm32f103rc application.hex
pyocd gdbserver -t stm32f103rc
```

pyOCD's CMSIS-DAP v2 matcher uses the interface string `CMSIS-DAP`, which the
descriptor set provides.  pyOCD 0.46.1 lists the probe as
`Dangerous Prototypes Bus Pirate v4 CMSIS-DAP` with UID `00000001`; target
operations still need hardware.  Choose the probe with `--uid` if more than
one CMSIS-DAP probe is attached.

### Host drivers (not validated)

- **Linux:** grant the user access to `04d8:fb01` with a udev rule or run the
  host tool with the appropriate permissions.
- **Windows:** bind the vendor interface to WinUSB/libusb (for example with
  Zadig) before OpenOCD or pyOCD can open it.  A first-time binding may reset
  the device; the firmware re-enumerates the same DAP identity.

## Licensing

The SWD core is GPL-3.0-only; the BP-added USB/build code is Apache-2.0; the
imported Free-DAP core remains BSD-3-Clause.  See
[the firmware licensing map](../../../Firmware/programmer_cmsis_dap/README.licensing.md).

## What is still pending

- nRESET electrical pulse: **PASS** — 10.01 ms low, 3.44 V high; release to the
  next request 11.63 ms (10 ms settle + host gap).
- SWD with a real target: **PASS on a Dollatek RP2040** - multi-drop DP,
  both Cortex-M0+ cores, halt/resume, SRAM read/write, hardware breakpoint,
  SYSRESETREQ and flash erase/program/read.
- Target USB CDC: **PASS** - MicroPython enumerated as `2E8A:0005` on COM4;
  the REPL returned `RP2040-USB-OK 42`.
- SWO capture: pending; the RP2040 board does not expose a SWO pad.
- pyOCD/OpenOCD target sessions: **PASS**; a GDB session through either host
  is still pending.
- OpenOCD flash programming: OpenOCD 0.12 reports `Unknown flash device
  (ID 0x00184068)` for this board.  OpenOCD dev head `eda6152` identifies the
  Boya BY25Q128AS (`0x184068`, 16 MiB) and writes/verifies; pyOCD also works.
  See [the RP2040 end-to-end procedure](../../dev/swd-rp2040-e2e.md).
- Clock calibration: the request is not the actual rate — 1 M→357 kHz,
  500 k→250 kHz, 250 k→156.25 kHz, 100 k→71.43 kHz.  Re-measure on the
  `-mlarge-code` V4 build before deciding whether ~357 kHz is acceptable.
- The idle value: five minutes is verified mechanically (295 s) but is short
  for a GDB session.  Recommended: 30 minutes, with the vendor exit for an
  immediate return; no timeout is the alternative.  Record the choice.

Until those checks are recorded, this page describes the intended interface,
not a tested probe.

## Related docs

- [Build and test entry points](../../dev/swd-cmsis-dap-starter.md).
- [No-target test battery](../../dev/swd-test-battery.md).
- [RP2040 end-to-end validation](../../dev/swd-rp2040-e2e.md).
- [Complete build investigation and acceptance matrix](../../dev/swd-cmsis-dap-investigation.md).
- [USB core](../../core/usb.md) and the
  [AVRISP-MKII personality](../avrisp/README.md), whose re-enumeration and
  endpoint 2 handling this transport follows.
- [Flashing the firmware](../../dev/flashing.md).
- [Building the firmware](../../dev/building.md).
