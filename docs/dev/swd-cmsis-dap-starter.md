# CMSIS-DAP v2 / SWD — starter branch

**Status:** core and USB personality implemented as a runtime personality in
the default v4 image. This branch contains the design base, the complete build
investigation, the v4 Free-DAP configuration, the two-function DAP wrapper, the
v2.1 atomic-command layer, the host-native conformance harness and the v4 USB
bulk personality. The personality is entered from `BBIO1` with byte `0x0A` and
restores CDC when it ends. An RP2040 multi-drop target is bench-validated for
attach, both Cortex-M0+ cores, halt/resume, SRAM read/write, hardware
breakpoint, SYSRESETREQ and pyOCD flash erase/program/read.  SWO and a GDB
session remain pending.

This is the SWD sibling of the AVRISP-MKII personality: the v4 enumerates as a
standard CMSIS-DAP v2 probe over USB bulk, and OpenOCD/pyOCD/GDB use it
directly. It is not a custom host protocol, and it is not the OpenOCD Bus
Pirate serial adapter.

## Base

- Branch: `feat/cmsis-dap-swd`
- Base: `flash/combined-final` (`e847100f`)
- Worktree: `bpv4-swd`
- Target: v4 only; the v3 has no USB device port.

## Architecture

```
CMSIS-DAP v2 protocol  (the contract)
        |
        +-- Free-DAP core                    <- one implementation
        |
        +-- v4 USB bulk + SWD pins           <- the Bus Pirate port
        |
        +-- OpenOCD / pyOCD / GDB            <- the host
```

- **Protocol:** CMSIS-DAP v2; OpenOCD/pyOCD are the clients.
- **Core:** Free-DAP. It is one implementation of the protocol; it is not
  combined with the CMSIS-DAP reference firmware or DAPLink.
- **Transport:** a v4 USB vendor-class bulk personality, reusing the
  AVRISP-MKII re-enumeration pattern.
- **Pins:** SWCLK on `CLK`, SWDIO on `MOSI`, optional nRESET on `AUX` or `CS`,
  ground, 3.3 V target reference.
- **Host:** OpenOCD or pyOCD with the standard CMSIS-DAP driver, then GDB. No
  custom host tool.

## What is in this branch

- [swd-cmsis-dap-investigation.md](swd-cmsis-dap-investigation.md) — the
  complete build specification and acceptance matrix.
- [swd-rp2040-e2e.md](swd-rp2040-e2e.md) — the RP2040 end-to-end validation,
  full test image procedure and restore.
- `Firmware/programmer_cmsis_dap/` — `dap_config.h`, `dap_core.c/h`,
  `dap_queue.c/h`, `cmsis_dap.c/h`, `usb_cmsis_dap.c/h` and the imported
  Free-DAP core. See its
  [README](../../Firmware/programmer_cmsis_dap/README.md) for the pin map,
  clock scaling, atomic-command and USB framing.
- `Firmware/tests/test_cmsis_dap.py` — host-native core conformance tests with
  a simulated SWD target.
- `docs/programmers/cmsis_dap/README.md` — entry/exit, wiring and host setup.
- Entry is `BBIO1` byte `0x0A`; the default v4 image includes the personality
  and the normal CDC image is unchanged. There is no separate build.

## Next steps

1. Validate the `0x0A` entry, 120 s startup budget, CDC restore and `BBIO1`
   return path on the bench.
2. Determine the idle exit with a GDB session idle at 1, 5 and 30 minutes;
   choose five minutes, a longer value, no timeout, or vendor-exit only.
3. Measure SWCLK/SWDIO timing and the real clock ceiling on the v4.
4. Validate the final USB descriptors and one-packet EP2 request/response
   framing.
5. Run OpenOCD and pyOCD against the RP2040 multi-drop target (**done**) and
   the STM32 single-drop targets (pending).
6. Add and validate the SWO trace layer.
7. Work through the investigation's complete acceptance matrix.

## Build and test entry points

- Default image: `make -C Firmware BP_VERSION=V4` (includes the personality).
- There is no separate CMSIS-DAP build; the v3 does not include it.
- Native tests: `python Firmware/tests/test_cmsis_dap.py`; the host
  validation commands are in the investigation.

## Completion

The build is complete when the investigation's acceptance matrix passes: the
full SWD debug/trace command set, OpenOCD/pyOCD/GDB, SWO, multi-drop,
Windows/Linux host validation and no regression to the default image. The
investigation is the source of truth; this page is only the starting point.
