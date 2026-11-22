# CMSIS-DAP v4 no-target test battery

**Status:** in progress.  USB, lifecycle and host-discovery tests pass without a
target; scope timing is partly measured.  Target-dependent tests are listed at
the end and cannot run until an ARM Cortex-M target is available.

Bench: Bus Pirate v4, bench image `8bb9c8ba` (WinUSB bound), OWON VDS1022I,
no target.  The branch adds the vendor-exit IN flush and the license split;
those are not in the bench image.

## Setup

- Enter the personality from `BBIO1` with `0x0A`; the probe re-enumerates as
  `04D8:FB01` with interface string `CMSIS-DAP`.
- Scope: CH1 → CLK (header pin 2), CH2 → MOSI (pin 1), both grounds → GND
  (pin 12).  The VDS1022I is isolated; the grounds are mandatory.
- `pyusb` with WinUSB; `pyocd` 0.46.1 or later.
- No target, no pull-ups, no target supply.

## Automated USB battery

```
python Firmware/tests/cmsis_dap_battery.py --enter \
  --libusb-dir <libusb-1.0.dll directory> --json <report.json>
```

Result on `8bb9c8ba`: **37 passed, 0 failed**.

| ID | Test | Result |
|---|---|---|
| USB01–07 | `DAP_Info` vendor/product/serial/CMSIS version/firmware/capabilities/packet size | PASS |
| USB08/08b/08c | Connect SWD, Disconnect, Connect again | PASS |
| USB09–11 | TransferConfigure, clock 1 MHz, clock 0 rejected | PASS |
| USB12–14 | SWJ pins nRESET high/low/high, read-back 0x83/0x03 | PASS |
| USB15–19 | SWJ sequence, line reset, JTAG-to-SWD, SWD-to-dormant, TARGETSEL | PASS |
| USB20–25 | Transfer/TransferBlock no target (no-ACK accepted), WriteABORT, Delay, ResetTarget, HostStatus | PASS |
| USB26–27 | ExecuteCommands, QueueCommands | PASS |
| USB28–29 | Exact 64-byte request, bare ZLP ignored | PASS |
| USB30–33 | Truncated clock/WriteABORT, oversized block, unknown command → `0xFF` | PASS |
| USB35–36 | TransferAbort no reply then Info, Disconnect | PASS |
| USB37 | Vendor exit `[0x80,0x00]` reply | not run in the battery; see lifecycle |

## Lifecycle

| Test | Result |
|---|---|
| Normal CDC boot, `BBIO1` entry | PASS |
| `0x0A` → `04D8:FB01`, product/interface strings | PASS |
| 120 s startup timeout → CDC + `BBIO1` + `0x0F` terminal | PASS |
| Idle after a request: 295 s → CDC | PASS |
| AVRISP-MKII `0x08` → `03EB:2104`, 120 s → CDC | PASS |
| Vendor exit → CDC | PASS; on the bench image the reply is not delivered (pipe error). The branch waits for the IN flush; confirm after reflash |
| USB bus reset (`dev.reset()`) | Device reset OK; **re-enumerated as `04D8:FB01` and continued as DAP** — it does not return to CDC |
| Interface deconfiguration | not yet tested |

The USB-reset behaviour is intentional for a debug probe and is now documented;
the probe is expected to survive a host reset.  Use the idle budget, vendor
exit or a board reset to leave.

## Host discovery

| Host | Result |
|---|---|
| pyOCD 0.46.1 `pyocd list` | PASS — `Dangerous Prototypes Bus Pirate v4 CMSIS-DAP`, UID `00000001` |
| OpenOCD `interface/cmsis-dap.cfg`, `cmsis-dap backend usb_bulk` | pending install |
| WinUSB binding | PASS |

## Scope timing

| ID | Test | Result |
|---|---|---|
| S01 | Full 255-bit 0xAA burst at 1 MHz request | PASS — 357.1 kHz, 255 clocks, LSB-first bits, 0/3.5 V |
| S02 | Clock sweep: 100 k / 250 k / 500 k / 1 M requests | PASS — see the table below |
| S03 | Line reset / JTAG-to-SWD / dormant / TARGETSEL on the wire | command-level PASS; scope decode pending |
| S04 | nRESET/AUX pulse from `SWJ_Pins`/`ResetTarget` | command-level PASS; scope capture pending |
| S05 | SWDIO setup/hold at ~360 kHz | 1.2 µs setup / 1.5 µs hold (10 MS/s capture) |

| Requested | Measured | Period | High / low | Duty |
|---:|---:|---:|---:|---:|
| 1,000,000 Hz | **357.1 kHz** | 2.80 µs | 1.60 / 1.00 µs | 0.62 |
| 500,000 Hz | **250.0 kHz** | 4.00 µs | 2.40 / 1.60 µs | 0.60 |
| 250,000 Hz | **156.25 kHz** | 6.40 µs | 3.60 / 2.80 µs | 0.56 |
| 100,000 Hz | **71.43 kHz** | 14.0 µs | 7.40 / 6.60 µs | 0.53 |

The bit pattern is LSB-first 0xAA at every rate.  The requested rate is not the
actual rate: the GPIO bit-loop overhead is about 1.6 µs per period plus about
0.62 µs per delay step.  The maximum with the current 1 MHz clamp is ~357 kHz.
For a first target, request 1 MHz for ~357 kHz or 500 kHz for ~250 kHz.

## Pending and target-dependent

- Reflash the branch image and confirm the vendor-exit reply flush.
- Complete the sequence/nRESET scope captures.
- OpenOCD discovery.
- Target tests: IDCODE, DP/AP access, ACK/WAIT/FAULT, parity, flash
  erase/program/verify, breakpoints, halt/resume, multi-drop with real DPs,
  SWO, OpenOCD/pyOCD/GDB sessions.

## Reuse

- USB battery: `Firmware/tests/cmsis_dap_battery.py`.
- Scope capture: `Firmware/tests/cmsis_dap_scope_full.py` (run first; it opens
  the scope and waits for `scope_go`) and
  `Firmware/tests/cmsis_dap_pattern_gen.py` (enters `0x0A`, creates the marker,
  generates 255-bit 0xAA, then vendor-exits).
- The scope scripts expect the OWON VDS1022 API at
  `Bus_Pirate/.bpv4-work/owon` and the libusb-1.0 DLL from the local Python
  environment; adjust the paths at the top of each script for another host.
- Native core tests: `python Firmware/tests/test_cmsis_dap.py`.
