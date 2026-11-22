# CMSIS-DAP v2 native SWD probe — complete build investigation

**Status:** starter design. This page is the complete build specification for
the native CMSIS-DAP v2 personality on the Bus Pirate v4. It is not an MVP
list; it defines the full SWD product and the acceptance matrix.

Base: `flash/combined-final` (`dfaad58e`). Branch: `feat/cmsis-dap-swd`.
Target: v4 only. The v3 has no USB device port and is outside this build.

## 1. Goal

Make the v4 enumerate as a standard CMSIS-DAP v2 debug probe over USB bulk,
with SWD on the header, so OpenOCD, pyOCD and GDB can debug and program ARM
Cortex-M targets with no custom host tool. This is the SWD sibling of the
AVRISP-MKII personality: one native USB personality entered at runtime from
the binary layer, one standard host protocol, and the host owns the
target-specific algorithms. It is not a separate firmware image.

## 2. Completeness definition

**Complete SWD build** means all of the following, with no scope cut:

- CMSIS-DAP v2 command surface used by SWD debug and SWO trace.
- SWD physical layer and every SWD sequence the standard exposes.
- USB CMSIS-DAP v2 bulk transport.
- OpenOCD/pyOCD/GDB validation on real targets, on Windows and Linux.
- SWO UART and Manchester trace.
- Multi-drop and dormant-to-SWD.
- User and maintainer documentation.
- No regression to the normal CDC boot or the AVRISP-MKII personality.

JTAG, CMSIS-DAP UART commands and vendor commands are **separate non-SWD
features**, not silent omissions. They are listed in §4 and are not part of
the SWD acceptance matrix. If a combined image with JTAG/UART is wanted later,
it is an extension of the same personality, not a different architecture.

## 3. Architecture

```
Host: OpenOCD / pyOCD / GDB
  |  CMSIS-DAP v2 over USB bulk
v4 firmware:
  USB bulk interface -> CMSIS-DAP command layer -> SWD physical layer
  |                                              |
  |                                              +-- SWO capture
  +-- descriptors / re-enumeration
Target: ARM Cortex-M SWD (SWCLK, SWDIO, nRESET, SWO optional)
```

Components:

- **Protocol contract:** CMSIS-DAP v2. It is not implemented as a second
  component; it is the interface both sides speak.
- **DAP core:** Free-DAP. One implementation of the contract, not combined
  with the CMSIS-DAP reference firmware or DAPLink.
- **Bus Pirate port:** the v4 USB bulk personality, SWD pins, timing and
  integration.
- **Host:** OpenOCD or pyOCD with the standard CMSIS-DAP driver, then GDB.

## 4. CMSIS-DAP v2 command surface

| Command | ID | SWD complete | Notes |
|---|---:|---|---|
| `DAP_Info` | `0x00` | yes | vendor/product/serial/version/capabilities/packet size |
| `DAP_HostStatus` | `0x01` | yes | host LED/state; no target effect |
| `DAP_Connect` | `0x02` | yes | select SWD |
| `DAP_Disconnect` | `0x03` | yes | release pins |
| `DAP_TransferConfigure` | `0x04` | yes | idle cycles, retry, match retry |
| `DAP_Transfer` | `0x05` | yes | DP/AP single and posted reads/writes |
| `DAP_TransferBlock` | `0x06` | yes | block transfers |
| `DAP_TransferAbort` | `0x07` | yes | abort a queued transfer |
| `DAP_WriteABORT` | `0x08` | yes | DP ABORT register |
| `DAP_Delay` | `0x09` | yes | host-requested delay |
| `DAP_ResetTarget` | `0x0A` | yes | nRESET and reset sequence |
| `DAP_SWJ_Pins` | `0x10` | yes | SWCLK/SWDIO/nRESET levels and read-back |
| `DAP_SWJ_Clock` | `0x11` | yes | SWD clock selection |
| `DAP_SWJ_Sequence` | `0x12` | yes | arbitrary SWJ bit sequence |
| `DAP_SWD_Configure` | `0x13` | yes | turnaround and data phase |
| `DAP_SWD_Sequence` | `0x1D` | yes | line reset, dormant, multi-drop, input/output |
| `DAP_SWO_Transport` | `0x17` | yes | UART or Manchester |
| `DAP_SWO_Mode` | `0x18` | yes | trace mode |
| `DAP_SWO_Baudrate` | `0x19` | yes | trace baud rate |
| `DAP_SWO_Control` | `0x1A` | yes | start/stop |
| `DAP_SWO_Status` | `0x1B` | yes | running/overflow counts |
| `DAP_SWO_ExtendedStatus` | `0x1E` | yes | extended status |
| `DAP_SWO_Data` | `0x1C` | yes | buffered trace data |
| `DAP_QueueCommands` | `0x7E` | yes | atomic command queue (v2.1) |
| `DAP_ExecuteCommands` | `0x7F` | yes | execute queued commands (v2.1) |
| `DAP_JTAG_Sequence` | `0x14` | no | JTAG transport |
| `DAP_JTAG_Configure` | `0x15` | no | JTAG transport |
| `DAP_JTAG_IDCODE` | `0x16` | no | JTAG transport |
| UART commands | v2.1 | no | separate UART bridge feature |
| Vendor commands | `0x80`–`0x9F` | no | optional extension hooks |

Free-DAP implements the core DAP commands, SWJ, SWD Configure/Sequence and
optional JTAG. The complete build adds the **SWO** and **atomic/queued**
commands. JTAG, UART and vendor commands remain separate non-SWD features.

## 5. USB transport

- **Class:** vendor-specific, CMSIS-DAP v2 bulk. No HID interface.
- **Endpoints:** one bulk OUT and one bulk IN; 64-byte full-speed packets;
  DAP packet size from `DAP_Info`.
- **Framing:** one 64-byte bulk packet is one complete DAP request; a short
  packet is also complete.  The response is one packet of up to 64 bytes.  No
  ZLP terminator is used; a stray ZLP is ignored.
- **Descriptors:** CMSIS-DAP product string, serial number, capabilities; a
  dedicated PID under the Bus Pirate VID. Candidate `0x04D8:0xFB01`; confirm
  the final value before release.
- **Re-enumeration:** reuse the AVRISP-MKII vendor-class detach/attach path.
  The personality is entered from `BBIO1` with byte `0x0A`; it is part of the
  default v4 image, not a separate build.  On the idle budget, a USB
  reset/deconfiguration or the vendor exit it releases the pins and restores
  CDC.
- **Host drivers:** WinUSB/libusb on Windows, usbfs/libusb on Linux. OpenOCD
  and pyOCD already support CMSIS-DAP v2 bulk.
- **Recovery:** truncated requests return `0xFF`; attach attempts are bounded
  and the personality keeps retrying while the host holds reset; pins are
  released on disconnect.

## 6. SWD physical layer

- **Pins:** SWCLK = `CLK`, SWDIO = `MOSI`, nRESET = `AUX` or `CS` (optional),
  GND, 3.3 V target reference. SWO = `MISO` or `AUX` (input).
- **Direction:** SWDIO is push-pull, bidirectional; the PIC24 pin switches
  between output and input with a turnaround. It is not open-drain.
- **Clock:** request 1 MHz for about 357 kHz or 500 kHz for about 250 kHz; the
  requested rate is not the actual rate.  `DAP_SWJ_Clock` maps the request to
  the delay.  Validate the pulse widths with a logic analyser before claiming a
  rate.
- **Bench clock (2026-11-22, build `8bb9c8ba`, OWON VDS1022I):** a full
  255-bit 0xAA burst at a 1 MHz request measured **357.1 kHz** (period
  2.80 µs, high 1.60 µs, low 1.00 µs, duty 0.62; 0/3.5 V levels).  An earlier
  10 MS/s capture measured 370.4 kHz.  The full burst has exactly **255
  clocks** and the bits are LSB-first (`0101…`).  Clock sweep:
  1 M→357.1 k, 500 k→250 k, 250 k→156.25 k, 100 k→71.43 k.  The overhead is
  about 1.6 µs per period plus about 0.62 µs per delay step, so the 1 MHz
  request is not reached and ~357 kHz is the current maximum under the 1 MHz
  clamp.  Calibrate or optimize the bit loop only with a target for
  ACK/timing validation.
- **Sequences:** line reset (at least 50 clocks with SWDIO high), JTAG-to-SWD
  (`0xE79E`), SWD-to-JTAG, dormant, multi-drop target selection, idle cycles.
- **Transfers:** DP/AP request, parity, ACK (OK/WAIT/FAULT), turnaround,
  posted reads, block transfers, ABORT.
- **Reset:** `DAP_ResetTarget` drives nRESET and returns the reset result;
  `DAP_SWJ_Pins` can read the pin back.
- **Electrical:** 3.3 V only for SWD; the v4 header is 5 V safe but the target
  is not. Ground is mandatory. A series resistor on SWDIO is optional and
  target-dependent.

## 7. DAP core and extensions

- Import Free-DAP `dap.c`, `dap.h` and the SWD physical layer into
  `Firmware/programmer_cmsis_dap/`.
- Implement `dap_config.h` for the v4: pin read/write/direction, clock delay,
  LED, nRESET, packet size and capabilities.
- Add the SWO layer: `DAP_SWO_Transport`, `Mode`, `Baudrate`, `Control`,
  `Status`, `ExtendedStatus`, `Data`; UART and Manchester capture; ring
  buffer; overflow counters.
- Add the atomic/queued command layer: `DAP_QueueCommands` and
  `DAP_ExecuteCommands`, including abort and error propagation.
- Keep JTAG, UART and vendor commands behind separate compile options; they
  are not part of the SWD acceptance.
- The DAP core carries no target database and no flash algorithm; OpenOCD and
  pyOCD supply those.

## 8. Firmware integration

- New directory: `Firmware/programmer_cmsis_dap/`.
  - `cmsis_dap.c/h` — personality entry, request loop, command dispatch.
  - `dap_config.h` — v4 pin/timing configuration for Free-DAP.
  - `dap/` — imported Free-DAP core, with upstream attribution.
  - `swd_phy.c/h` — SWCLK/SWDIO direction and timing.
  - `swo.c/h` — UART/Manchester capture, buffer and status.
  - `usb_cmsis_dap.c/h` — bulk endpoints, descriptors, re-enumeration.
- `Firmware/configuration.h`:
  - `BP_ENABLE_CMSIS_DAP_SUPPORT`, enabled in the default v4 feature block.
  - `BP_CMSIS_DAP_SWO`, on for the complete build.
  - `BP_CMSIS_DAP_JTAG`, off; `BP_CMSIS_DAP_UART`, off; vendor hooks off
    except the `[0x80, 0x00]` exit.
  - Reject `BUSPIRATEV3` with a compile error.
- `Firmware/Makefile`: add the source list to the v4 build; no separate
  artifact.  The default image is `bpv4.hex`.
- `Firmware/protocol_binary/binary_io.c`: add the `0x0A` entry;
  `Firmware/programmer_cmsis_dap/cmsis_dap.c` owns the blocking personality
  lifecycle.  `main.c` boots CDC normally and is not changed.
- **Build:** one default v4 image.  CMSIS-DAP and AVRISP-MKII are runtime
  personalities entered from `BBIO1`; there is no dedicated image or variant.
- **Resource budget:** measure flash and RAM. If the default image does not
  fit, reduce only non-SWD features (JTAG/UART/vendor) or optimize; do not
  cut SWD/SWO acceptance.

## 9. Host validation

### OpenOCD

```
source [find interface/cmsis-dap.cfg]
transport select swd
adapter speed 1000
source [find target/stm32f1x.cfg]
```

Validate `init`, `halt`, `reset`, `mdw`/`mww`, `flash write_image`,
breakpoints and watchpoints. SWO uses the OpenOCD TPIU/ITM configuration for
the target.

### pyOCD

Validate `pyocd list`, `pyocd commander`, `pyocd flash`, `pyocd gdbserver`,
breakpoints and SWO.

### GDB

Connect through OpenOCD or pyOCD; load, step, break, watch and reset.

### Targets

- STM32F103RFT6/RBT6 — Cortex-M3, baseline SWD and SWO.
- STM32G071RB — Cortex-M0+, no SWO/ITM.
- STM32F401RB/F411RE — Cortex-M4F, SWO.
- STM32H503RB + STM32H523RET6 — two LQFP64 packages for the phase-5
  multi-drop chain; target IDs 0x04740041 and 0x04780041 (ST AN6382).
- RP2040 — fallback multi-drop reference: core 0, core 1 and rescue DPs on one
  SWD v2 bus.  RP2350 has one DP and does not replace it.

### Hosts

- Windows 10/11 with WinUSB/libusb.
- Linux with udev/libusb.
- OpenOCD and pyOCD versions recorded in the validation notes.

## 10. Test plan

### Native

- DAP framing: every command in §4, one-packet requests, short reads.
- SWD bit-level: line reset, JTAG-to-SWD, parity, ACK, turnaround, posted
  reads, block transfers, abort.
- SWO: UART and Manchester decode, ring buffer, overflow, start/stop.
- USB: descriptors, endpoint state, `0x0A` entry/exit, disconnect/re-enumerate,
  malformed requests, oversized requests.
- Build: v3 rejected, v4 default includes the personality; size and normal
  CDC boot.

### Bench

- Entry/exit: `BBIO1` `0x0A` → DAP enumeration; idle, USB reset and the vendor
  exit restore CDC and `BBIO1`; `0x0F` returns to the terminal.
- Idle policy: run a GDB session idle at 1, 5 and 30 minutes.  Verify the
  provisional five-minute exit, the immediate `[0x80, 0x00]` exit and the USB
  reset exit.  Choose the final idle budget: five minutes, a longer value, no
  timeout, or vendor-exit only; record the decision.
- IDCODE, DP/AP read/write, memory, flash erase/program/verify.
- Halt/resume, breakpoints, watchpoints, reset.
- SWO trace in UART and Manchester modes.
- Multi-drop and dormant-to-SWD.
- Windows and Linux with OpenOCD and pyOCD.
- Regression: normal CDC boot, AVRISP-MKII personality, host `bp` tests, docs
  links.

### Bench results (2026-11-22, v4 final image `aef50fcb`)

- **PASS:** normal CDC boot, banner and `HiZ>` prompt.
- **PASS:** 20 × `0x00` → `BBIO1`.
- **PASS:** `BBIO1` `0x0A` → `04D8:FB01` with product string
  `Bus Pirate v4 CMSIS-DAP`; no CDC port while active.
- **PASS:** after the 120 s startup timeout, CDC `04D8:FB00` returns and
  `0x0F` answers `0x01` with the banner and `HiZ>` prompt.  This validates the
  exit/restore path.
- **PASS:** AVRISP-MKII `0x08` still enumerates `03EB:2104`; its 120 s startup
  timeout restores CDC and the terminal.  Both personalities coexist in the
  default image.
- **PASS (pyusb/WinUSB):** interface string `CMSIS-DAP`; product
  `Bus Pirate CMSIS-DAP`; serial `00000001`; CMSIS-DAP version `2.1.0`;
  firmware version `9.0`; capabilities `0x11`; packet count 1; packet size 64.
- **PASS:** `DAP_Connect` SWD; `DAP_SWJ_Clock` 1 MHz accepted and 0 rejected;
  `DAP_SWJ_Pins` nRESET high/low read-back 0x83/0x03 and SWDIO high/low.
- **PASS:** `DAP_SWJ_Sequence`; `DAP_SWD_Sequence` line reset and TARGETSEL;
  no target returns input `0x1F` without hanging.
- **PASS:** `DAP_Transfer` DP IDCODE and `DAP_TransferBlock` with no target
  return a no-ACK result and do not hang.
- **PASS:** `DAP_ExecuteCommands` and `DAP_QueueCommands` both return
  `[0x7F, 2, 0x10, 0x83, 0x09, 0x00]`.
- **PASS:** an exact 64-byte `DAP_Transfer` request is processed as one packet;
  truncated clock/WriteABORT and an oversized TransferBlock return `0xFF`.
- **PASS:** the vendor exit `[0x80, 0x00]` returns `8000` and restores CDC on
  the final image.
- **PASS:** a request followed by an idle host exits after **295 s** (the
  five-minute budget) and restores CDC.  The mechanism works; the final value
  is a product decision.  Five minutes is short for a GDB session; 30 minutes
  is the recommended compromise, with the vendor exit for immediate return.
- **PASS (scope, OWON VDS1022I):** a full 255-bit 0xAA burst at a 1 MHz
  request measured **357–370 kHz** (2.80 µs period, 1.60 µs high, 1.00 µs low,
  0/3.5 V levels); exactly **255 clocks**; bits LSB-first (`0101…`).  The
  clock sweep is 500 k→250 kHz, 250 k→156.25 kHz and 100 k→71.43 kHz.  The
  1 MHz request is not reached; calibration is a target-time bug fix, not new
  architecture.
- **PASS (scope sequences):** line reset 56 clocks with SWDIO high; JTAG-to-SWD
  16 bits `0xE79E` LSB first (`0111100111100111`); SWD-to-dormant 16 bits
  `0xE3BC` LSB first (`0011110111000111`); TARGETSEL 102 clocks
  (56×1, `0x99`, 5 idle-high, `0x04740041` + parity).  The VDS1022 first
  acquisition is discarded because it can precede the channel settings; that
  was the earlier line-reset misdecode.
- **PASS:** `ResetTarget` blocks **20.4 ms** per call (10 ms low + 10 ms
  settle).  The CH2-on-AUX scope capture measures a **10.01 ms** low pulse at
  0 V, a 3.44 V high, and 11.63 ms from release to the next request (10 ms
  settle plus host gap).
- **PASS with behaviour note:** `dev.reset()` re-enumerated the same DAP
  identity and the personality continued; it does not return to CDC.  The docs
  now say that a USB bus reset keeps the probe available; idle, vendor exit,
  interface deconfiguration or a board reset are the leave paths.
  `SET_CONFIGURATION 0` cannot be sent through the Windows WinUSB backend
  (`NotImplementedError`), so the interface-deconfiguration path is code-only
  on this host.
- **PASS:** final image `aef50fcb` passes the full **40-test** USB battery,
  including the vendor exit (`8000` reply, CDC restored).
- **PASS:** OpenOCD 0.12.0 discovers the probe as `CMSIS-DAPv2` with atomic
  commands and FW 2.1.0; pyOCD 0.46.1 lists it.
- **Pending:** SWD timing with a real target, multi-drop with real DPs,
  OpenOCD/pyOCD target sessions, GDB and SWO.

### Acceptance

The build is complete only when:

1. Every SWD-complete command in §4 is implemented and covered by a native or
   bench test.
2. OpenOCD and pyOCD connect, halt, read/write memory, flash and debug a real
   target.
3. SWO works in UART and Manchester modes on a supported target.
4. Multi-drop and dormant-to-SWD work.
5. Windows and Linux hosts pass the same target matrix.
6. The default v4 image still boots CDC, the AVRISP-MKII personality still
   works, and the CMSIS-DAP personality enters and leaves through `BBIO1`.
7. The user and maintainer docs are updated and link-checked.

## 11. Documentation deliverables

- `docs/programmers/cmsis_dap/`: README, wiring, host setup, sessions, SWO,
  edge cases, limits.
- `docs/SPEC.md`: add the SWD/CMSIS-DAP personality row.
- `docs/dev/code-map.md`: file and symbol map.
- `docs/dev/verification.md`: basis for each SWD claim.
- `docs/dev/building.md`: the default v4 image includes the personality; no
  separate variant or artifact name.
- This investigation and the starter page.

## 12. Risks and decisions

| Risk | Mitigation |
|---|---|
| PIC24 SWD timing at 1 MHz | Start at 500 kHz; measure with a logic analyser; use Timer1/cycle-counted delays |
| USB bulk throughput | 64-byte packets; buffer complete requests; measure with OpenOCD/pyOCD |
| SWO Manchester decode | Use timer/CN capture; validate at 1–4 Mbit/s; keep a UART path |
| Flash/RAM budget | Measure early; drop only non-SWD JTAG/UART/vendor features |
| PID/driver | Use a dedicated PID; validate WinUSB/libusb on Windows and Linux |
| AVRISP-MKII coexistence | Second personality entered from `BBIO1`; one image, shared EP2 and `user_configured_init()` hook |
| v3 | No USB device; out of scope for the native probe |

Open decisions to close before implementation:

- Final USB PID and product string.
- SWO pin choice (`MISO` or `AUX`) and UART/timer routing.
- Final idle exit policy from the bench test: five minutes, longer, none, or
  vendor-exit only.
- Final SWD clock ceiling after timing validation.

## 13. Milestones to the complete build

1. USB personality entry (`BBIO1` `0x0A`), DAP core, `DAP_Info`/`Connect`/
   `Transfer`, SWD IDCODE, and the **SWD v2 sequence/TARGETSEL path** in the
   command surface.  The multi-drop path is designed in here; it is not bolted
   on later.
2. DP/AP memory access and OpenOCD/pyOCD flash programming.
3. Halt/resume, breakpoints, watchpoints, GDB.
4. SWO UART and Manchester.
5. Multi-drop validation on two different STM32H5 LQFP64 parts (or the RP2040
   reference) and Windows/Linux validation.
6. Docs, default-image size/regression and final acceptance.

Phase 5 is a validation milestone, not the first implementation and not a
future firmware or hardware version.  Multi-drop is part of this complete
build; the command path and DP-selection support exist from phase 1.

Each milestone is a step toward the complete §2 definition; none is a
permanent scope cut.

## 14. Validation hardware

### Is one STM32F103 high-density enough?

For the first end-to-end path, yes: USB enumeration, DAP, SWD IDCODE,
DP/AP, memory, flash, breakpoints and SWO on a Cortex-M3. For the complete
acceptance, no: it does not cover Cortex-M0+, a second flash algorithm or
vendor, multi-drop (the F103 is SW-DP v1) or a target with a different debug
implementation.

Recommended target set:

| Target | Core | Why it is needed |
|---|---|---|
| STM32F103RFT6 (768 KB) or RBT6 (128 KB) — LQFP64, QFP64-0.5 socket | Cortex-M3 | primary bring-up: SWD, high-density/medium-density flash, breakpoints, SWO (confirm PB3 is on the board header) |
| STM32G071RB (LQFP64) — fits the QFP64-0.5 socket; STM32G0B1VE only for an LQFP100 socket | Cortex-M0+ | limited breakpoints, no SWO/ITM, different debug and flash path |
| STM32F401RB or STM32F411RE (LQFP64) — fits the QFP64-0.5 socket; F407VE/F411VE only for LQFP100 | Cortex-M4F | SWO/ITM, more breakpoints, larger flash, second flash algorithm |
| **STM32H503RB + STM32H523RET6** — both LQFP64, 0.5 mm | Cortex-M33 | **bare-chip multi-drop pair for the QFP64-0.5 socket** — two packages, one DP each; target IDs 0x04740041 (H503) vs 0x04780041 (H523/533); the instance ID is 0 on all H5 parts, so same-group parts (H523 + H533) collide |
| RP2040 board (Pico 1, Pico H, RP2040-Zero) | Cortex-M0+ | **multi-drop reference (validation phase 5)**: core 0, core 1 and rescue DPs on one SWD v2 bus; OpenOCD/pyOCD already exercise it; does not fit the QFP64 socket.  Pico 2/RP2350 is not equivalent: RP2350 has a single DP |
| LPC55S69JBD64 (HTQFP64) | Cortex-M33 | not multi-drop: one SWJ-DP with CPU0/CPU1 APs; do not buy it for multi-drop |
| ChipWhisperer Husky (SWD/JTAG via OpenOCD MPSSE) | — | known-good reference probe, programmer and SWD/SWO capture; replaces an ST-Link |
| Husky logic analyzer / TraceWhisperer, or a separate ≥24 MHz analyzer | — | SWCLK/SWDIO timing and SWO waveform checks |

For the QFP64-0.5 socket, the single-drop set is **STM32F103RFT6/RBT6 +
STM32G071RB + optional STM32F411RE/F401RB**; all are LQFP64. **None of them
can do multi-drop**: the F103, G071 and F411 are SW-DP v1.

Multi-drop for this build has two routes:

- **Preferred bare-chip route: STM32H503RB + STM32H523RET6.** Multi-drop is
  a bus, not a single chip: this route uses **two separate LQFP64 packages**,
  each with one DP, wired to the same SWCLK/SWDIO. Both are 0.5 mm and fit
  the QFP64-0.5 socket. Their target IDs differ (H503 0x04740041, H523/H533
  0x04780041; ST AN6382), so they can be selected by TARGETSEL. All H5 parts
  hardcode the instance ID to 0, so two parts from the same target-ID group
  (for example H523 + H533) collide and cannot be multi-drop. Verify the
  OpenOCD H5 target support before buying.
- **Reference board: RP2040.** One RP2040 has three DPs on one SWD bus
  (core 0 0x01002927, core 1 0x21002928, rescue 0xF1002929), and OpenOCD/pyOCD
  already exercise the multi-drop path. It does not fit the QFP64 socket; it
  is the fallback reference, not the socket product. One RP2350 (Pico 2) has
  a single DP; its multi-drop support is for several RP2350 chips on one bus,
  so a single Pico 2 cannot validate multi-drop.
- **LPC55S69 is not a multi-drop target**: it has one SWJ-DP with CPU0/CPU1
  APs, not multiple DPs.

Socket note: every multi-drop QFN part is 0.4 mm pitch — RP2040 is QFN-56,
RP2350A/RP2354A are QFN-60, RP2350B/RP2354B are QFN-80 and the nRF5340 is
QFN-48. A QFN64-0.5 or QFN100-0.5 socket takes none of them, and no
multi-drop MCU is offered in a 64- or 100-pin 0.5 mm QFN.

The Husky can drive the multi-drop target through OpenOCD MPSSE; validate
that path before relying on it. The Bus Pirate CMSIS-DAP must implement
`DAP_SWD_Sequence` and the dormant/TARGETSEL sequence from the first
bring-up. Phase 5 is when multi-drop is validated; it is not a future
firmware or hardware version.

Package fit is not pin compatibility. If the socket is a ZIF/programming
socket, the package is enough. If it is a target board wired for the F103
pinout, a G0/F4 part will not work without a matching target board.

### Using the ChipWhisperer Husky as the reference

- The Husky supports SWD and JTAG through an emulated FTDI MPSSE interface,
  driven by OpenOCD. It is a **reference probe**, not a CMSIS-DAP probe under
  test.
- Use the side 20-pin JTAG header or the USERIO header in
  `target_debug_swd` mode: `D5` = SWCLK, `D6` = SWDIO, `D3` = TDO, `D7` =
  TDI, plus ground. Adapters to a 10-pin or 0.05-inch Cortex header work.
- OpenOCD uses ChipWhisperer's `cw_openocd.cfg`, then
  `transport select swd` and the target config. For the Bus Pirate probe,
  use the standard `interface/cmsis-dap.cfg` with the same target config; the
  comparison is then target-for-target.
- The Husky can program and recover the target over SWD, so no ST-Link is
  needed. It can also capture SWD traffic and Arm SWO/parallel trace through
  its logic analyzer/TraceWhisperer for timing and trace comparison.
- On Windows the Husky is single-process: disconnect the ChipWhisperer Python
  session before OpenOCD takes the USB device.
- For a high-density F103 target, use the target's own supply; the Husky's
  3.3 V target power is convenient for small boards.

Notes:

- All targets are 3.3 V. Use the target's own supply for the high-density
  board; connect grounds. Do not power a 5 V target from the 3.3 V rail.
- The F103 family has SWO, but the board must expose PB3 (or the SWO pin) on
  the debug header. If it does not, wire it or use the F407/nRF52 for SWO.
- Manchester SWO is uncommon; UART SWO is the normal target mode. The complete
  build supports both, but Manchester validation may need a signal generator
  or an FPGA target.
- The Pico's debug connector has SWCLK, SWDIO and GND; use the RUN pin for
  reset if nRESET is needed.

## 15. Reusable starters

| Source | What to reuse | Role |
|---|---|---|
| Free-DAP (`ataradov/free-dap`) | `dap.c`, `dap.h`, `SW_DP.c`, `dap_config.h` template; SAM D11/D21 and RP2040 platform examples | **primary DAP core**; portable C, SWD and optional JTAG |
| CMSIS-DAP reference (`ARM-software/CMSIS-DAP`) | full command set, SWO, atomic commands, validation projects | full reference; use for missing handlers, do not combine with Free-DAP |
| DAPLink (`ARMmbed/DAPLink`) | `swd_host.c`, SWO/USB/command reference | full ARM probe reference; heavy |
| dap42 (`devanlai/dap42`) | compact CMSIS-DAP v2 command loop and USB bulk/HID handling for STM32F042 | small-probe reference |
| Black Magic Debug | SWD, SWO, breakpoint/watchpoint and GDB-server reference | full debugger reference; not a PIC24 port |
| In-tree `Firmware/programmer_avrisp/` | vendor-class USB personality, re-enumeration, endpoint buffering, watchdogs | **primary v4 USB starter** |
| In-tree `Firmware/core_usb/` | v4 USB device stack and descriptors | use; do not replace with a new stack |
| In-tree `Firmware/protocol_uart/` | UART receive path | reuse for SWO UART capture |
| In-tree `Firmware/Makefile`, `configuration.h`, `docs/dev/avrisp-design-notes.md` | build flag, source list, personality integration | follow the AVRISP-MKII pattern |
| OpenOCD / pyOCD | standard host validation | no custom host tool |
| ChipWhisperer Husky + OpenOCD | reference SWD/JTAG probe, target programming, SWD/SWO capture | known-good comparison; not the probe under test |

Rules:

- Choose **one DAP core**: Free-DAP or the CMSIS-DAP reference/DAPLink. Do not
  vendor two cores into the same personality.
- Use the other projects as references for missing pieces: SWO and atomic
  commands from CMSIS-DAP/DAPLink, compact USB framing from dap42, debug
  behavior from Black Magic.
- No PIC24 CMSIS-DAP port was found. The portable Free-DAP core plus the
  in-tree AVRISP-MKII USB pattern is the shortest complete path.
- The v3 is not a USB device; it is not part of this native probe build.
