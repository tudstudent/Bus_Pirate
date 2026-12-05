# CMSIS-DAP v4 no-target test battery

**Status:** USB, lifecycle, host-discovery, wire-sequence and nRESET-pulse
tests pass without a target.  An RP2040 multi-drop target has now been
validated for attach, both cores, halt/resume, SRAM, hardware breakpoint,
SYSRESETREQ, flash erase/program/read and target USB CDC with pyOCD 0.46.1
and OpenOCD dev head `eda6152`.  OpenOCD 0.12 can debug but cannot program this
board's QSPI flash; SWO and a GDB session remain open.  See
[swd-rp2040-e2e.md](swd-rp2040-e2e.md) for the full procedure and commands.

Bench: Bus Pirate v4, image `6c263e88` (WinUSB bound); OWON VDS1022I for the
no-target timing; Dollatek RP2040 target for the target tests.

## Setup

- Enter the personality from `BBIO1` with `0x0A`; the probe re-enumerates as
  `04D8:FB01` with interface string `CMSIS-DAP`.
- Scope: CH1 → CLK (header pin 2), CH2 → MOSI (pin 1), both grounds → GND
  (pin 12).  The VDS1022I is isolated; the grounds are mandatory.
- nRESET capture: move CH2 to AUX (pin 5); CH1 stays on CLK and GND stays on
  pin 12.  No XM64 is needed.
- `pyusb` with WinUSB; `pyocd` 0.46.1 or later.
- No target, no pull-ups, no target supply.

The VDS1022 can return one frame captured before its channel range/offset
settings have settled.  The scope script therefore sleeps after configuring the
channels, waits for `scope_go`, and **discards the first acquisition**.  Without
that discard, a constant-high line reset can be misread as a mid-level signal;
that was the earlier non-uniform line-reset decode.

## Automated USB battery

```
python Firmware/tests/cmsis_dap_battery.py --enter --exit \
  --libusb-dir <libusb-1.0.dll directory> --json <report.json>
```

Result on `aef50fcb`: **40 passed, 0 failed** (including the vendor exit).

| ID | Test | Result |
|---|---|---|
| USB01–07 | `DAP_Info` vendor/product/serial/CMSIS version/firmware/capabilities/packet size | PASS |
| USB08/08b/08c | Connect SWD, Disconnect, Connect again | PASS |
| USB09–11 | TransferConfigure, clock 1 MHz, clock 0 rejected | PASS |
| USB12–14 | SWJ pins nRESET high/low/high, read-back 0x83/0x03 | PASS |
| USB12b/12c | SWJ pins SWDIO high/low, read-back bit 1 set/clear | PASS |
| USB15–19 | SWJ sequence, line reset, JTAG-to-SWD, SWD-to-dormant, TARGETSEL | PASS |
| USB20–25 | Transfer/TransferBlock no target (no-ACK accepted), WriteABORT, Delay, ResetTarget, HostStatus | PASS |
| USB26–27 | ExecuteCommands, QueueCommands | PASS |
| USB28–29 | Exact 64-byte request, bare ZLP ignored | PASS |
| USB30–33 | Truncated clock/WriteABORT, oversized block, unknown command → `0xFF` | PASS |
| USB35–36 | TransferAbort no reply then Info, Disconnect | PASS |
| USB37 | Vendor exit `[0x80,0x00]` reply | PASS — `8000` returned, CDC restored |

## Lifecycle

| Test | Result |
|---|---|
| Normal CDC boot, `BBIO1` entry | PASS |
| `0x0A` → `04D8:FB01`, product/interface strings | PASS |
| 120 s startup timeout → CDC + `BBIO1` + `0x0F` terminal | PASS |
| Idle after a request: 295 s → CDC | PASS |
| AVRISP-MKII `0x08` → `03EB:2104`, 120 s → CDC | PASS |
| Vendor exit → CDC | PASS — final image delivers the `8000` reply and restores CDC |
| USB bus reset (`dev.reset()`) | Device reset OK; **re-enumerated as `04D8:FB01` and continued as DAP** — it does not return to CDC |
| Interface deconfiguration | Not testable with the Windows WinUSB backend: `DEV.set_configuration(0)` and a raw `SET_CONFIGURATION 0` both return `NotImplementedError`.  The firmware path is the `usb_device_state` loop in `cmsis_dap.c`. |
| `ResetTarget` duration | 20.4 ms per call — 10 ms nRESET low + 10 ms settle, measured three times |
| `ResetTarget` electrical pulse | PASS — 10.01 ms low at 0 V, 3.44 V high; release-to-next-request 11.63 ms (10 ms settle + ~1.6 ms host gap) |

The USB-reset behaviour is intentional for a debug probe and is now documented;
the probe is expected to survive a host reset.  Use the idle budget, vendor
exit or a board reset to leave.

## Host discovery

| Host | Result |
|---|---|
| pyOCD 0.46.1 `pyocd list` | PASS — `Dangerous Prototypes Bus Pirate v4 CMSIS-DAP`, UID `00000001` |
| OpenOCD 0.12.0 `interface/cmsis-dap.cfg` | PASS — `CMSIS-DAPv2`, atomic commands, FW 2.1.0, interface ready (no-target warning only) |
| WinUSB binding | PASS |

## RP2040 target validation

Target: Dollatek RP2040, USB-powered and left in BOOTSEL mode.  Wiring:
GND-GND, BP `CLK`-`SWCLK`, BP `MOSI`-`SWDIO`.  No nRESET wire; the RP2040
config uses `SYSRESETREQ`.  No SWO pad is exposed.

| Test | Result |
|---|---|
| OpenOCD 0.12.0 attach | PASS — CMSIS-DAPv2, atomic commands, FW 2.1.0 |
| RP2040 multidrop DP | PASS — DPIDR `0x0bc12477`; DLPIDR `0x00000001` and `0x10000001` |
| Cores | PASS — both Cortex-M0+ r0p1 detected, 4 breakpoints / 2 watchpoints each |
| Halt / resume | PASS — core0 and core1 halted and resumed independently |
| CPUID | PASS — `0xE000ED00` reads `0x410CC601` on both cores |
| SRAM access | PASS — write/read `0x20000000` = `0x12345678` |
| Hardware breakpoint | PASS — breakpoint at SRAM `0x20001000`, `b .`, halted at `0x20001000` |
| SYSRESETREQ | PASS — both cores reset and halted at `0xEA` |
| pyOCD 0.46.1 | PASS — probe listed; connect, CPUID and PC read |
| pyOCD flash | PASS — 1 KiB pattern erased, programmed and read back at `0x10000000`; sector erased afterwards |
| Full image dump/write/readback | PASS — 2 MiB flash dumped blank (`0xFF`); MicroPython v1.29.0 (340,480 B) written at `0x10000000`; source and readback SHA-256 `7ddec240b08086c06f35cafef3268bf36ab9102091aee6aa23fa1b1eeeeaa8bc` match |
| Flash boot | PASS - after reset OpenOCD reads PC `0x10032590` inside the written image; flash words at `0x10000000` are `4b32b500 60582021 ...` |
| Target USB CDC | PASS - MicroPython enumerated as `2E8A:0005` on COM4; REPL `print("RP2040-USB-OK", 6*7)` returned `RP2040-USB-OK 42` |
| OpenOCD flash probe | OPEN - `Unknown flash device (ID 0x00184068)` for this board's QSPI flash; use pyOCD or extend the OpenOCD flash-ID table |

The target was in BOOTSEL during the initial tests.  This is real multi-drop
SWD, not a single-drop DP.  The Bus Pirate image was `6c263e88` (V4,
`-mlarge-code`).

OpenOCD 0.12 cannot program this board's QSPI flash because its ID is not in
the 0.12 table; pyOCD 0.46.1 performed the full image write.  MicroPython then
enumerated as `2E8A:0005` on COM4, and its REPL answered
`RP2040-USB-OK 42`.  The target flash was restored by writing and verifying a
344,064-byte `0xFF` image with OpenOCD dev, and the RP2040 returned to BOOTSEL.
A post-reset XIP dump reads `0x00` with blank flash, so it is not used as the
blank check.

## Scope timing

| ID | Test | Result |
|---|---|---|
| S01 | Full 255-bit 0xAA burst at 1 MHz request | PASS — 357.1 kHz, 255 clocks, LSB-first bits, 0/3.5 V |
| S02 | Clock sweep: 100 k / 250 k / 500 k / 1 M requests | PASS — see the table below |
| S03 | Line reset / JTAG-to-SWD / dormant / TARGETSEL on the wire | PASS — see the sequence table below |
| S04 | nRESET/AUX pulse from `SWJ_Pins`/`ResetTarget` | PASS — `ResetTarget` 10.01 ms low, 3.44 V high; scope CH2 on AUX |
| S05 | SWDIO setup/hold at ~360 kHz | 1.2 µs setup / 1.5 µs hold (10 MS/s capture) |

### Wire sequences

Captured with CH1 on CLK and CH2 on MOSI, no target.  Bits are in transmission
order (LSB first).

| Sequence | Clocks | Captured |
|---|---:|---|
| Line reset (`0x1D`, 56 output bits) | 56 | all `1` — SWDIO held high for the full reset |
| JTAG-to-SWD (`0x12`, 16 bits) | 16 | `0111100111100111` = `0xE79E` LSB first |
| SWD-to-dormant (`0x12`, 16 bits) | 16 | `0011110111000111` = `0xE3BC` LSB first |
| TARGETSEL (`0x1D`, 4 sequences) | 102 | 56×`1`, `0x99`, 5 idle-high clocks, then TARGETSEL `0x04740041` and parity |

The TARGETSEL tail decodes to `100000100000000000101110001000001`:
`0x04740041` LSB first followed by parity `1`.  The five clocks after `0x99`
are the input/direction-change window; with no target they read high.

### Clock sweep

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

- SWO: the Dollatek RP2040 board does not expose a SWO pad; still pending on
  a target with SWO.
- OpenOCD flash programming: OpenOCD 0.12 reports `Unknown flash device
  (ID 0x00184068)` for this board.  OpenOCD dev head `eda6152` identifies the
  Boya BY25Q128AS (`0x184068`, 16 MiB) and writes/verifies the image.  See
  [swd-rp2040-e2e.md](swd-rp2040-e2e.md).
- Timing on `6c263e88`: the V4 build now uses `-mlarge-code`; the scope
  numbers above are from `aef50fcb` and were not re-measured.
- GDB session through OpenOCD or pyOCD: not run; no ARM GDB is installed on
  this host.
- nRESET: not wired on this board; `SYSRESETREQ` was used instead.

## Reuse

- USB battery: `Firmware/tests/cmsis_dap_battery.py`.
- Scope capture: `Firmware/tests/cmsis_dap_scope_full.py` (opens the scope,
  configures the channels, discards the first acquisition and waits for
  `scope_go`) and `Firmware/tests/cmsis_dap_pattern_gen.py` (enters `0x0A`,
  creates the marker, generates the selected sequence, then vendor-exits).
  Select the sequence with `DAP_SEQ=aa|line_reset|jtag_swd|dormant|targetsel`
  (or `reset` for the nRESET pulse), the clock with `DAP_CLOCK`, and the run
  length with `GEN_SECONDS`.
- nRESET capture: with CH2 on AUX (pin 5), run
  `Firmware/tests/cmsis_dap_scope_reset.py` first, then the generator with
  `DAP_SEQ=reset`.  The reset scope script triggers on CH2 falling and measures
  the low pulse and following high time.
- The scope scripts expect the OWON VDS1022 API at
  `Bus_Pirate/.bpv4-work/owon` and the libusb-1.0 DLL from the local Python
  environment; adjust the paths at the top of each script for another host.
- Native core tests: `python Firmware/tests/test_cmsis_dap.py`.
- RP2040 end-to-end procedure: [swd-rp2040-e2e.md](swd-rp2040-e2e.md).
- UF2-to-binary test helper: `python Firmware/tests/cmsis_dap_uf2.py
  <input.uf2> <output.bin>`.
- Locked-chip no-reset DP scan: [swd-locked-dp-scan.md](swd-locked-dp-scan.md).
