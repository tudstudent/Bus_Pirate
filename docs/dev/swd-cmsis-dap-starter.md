# CMSIS-DAP v2 / SWD — starter branch

**Status:** core implemented. This branch contains the design base, the
complete build investigation, the v4 Free-DAP configuration, the two-function
DAP wrapper, the v2.1 atomic-command layer and a host-native conformance
harness. The USB bulk personality and build wiring are still separate work.

This is the SWD sibling of the AVRISP-MKII personality: the v4 enumerates as a
standard CMSIS-DAP v2 probe over USB bulk, and OpenOCD/pyOCD/GDB use it
directly. It is not a custom host protocol, and it is not the OpenOCD Bus
Pirate serial adapter.

## Base

- Branch: `feat/cmsis-dap-swd`
- Base: `flash/combined-final` (`dfaad58e`)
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
- `Firmware/programmer_cmsis_dap/` — `dap_config.h`, `dap_core.c/h`,
  `dap_queue.c/h` and the imported Free-DAP core. See its
  [README](../../Firmware/programmer_cmsis_dap/README.md) for the pin map,
  clock scaling and queue semantics.
- `Firmware/tests/test_cmsis_dap.py` — host-native core conformance tests with
  a simulated SWD target.
- No build flag, descriptor or USB transport is wired yet. The default v4
  image is unchanged, and no hardware validation has been performed.

## First implementation steps

1. Import the Free-DAP core into `Firmware/programmer_cmsis_dap/` and keep its
   upstream attribution.
2. Add `dap_config.h` for the v4 pins, direction control and timing.
3. Add the USB bulk personality, descriptors and re-enumeration; reuse the
   AVRISP-MKII vendor-class infrastructure.
4. Add `BP_ENABLE_CMSIS_DAP_SUPPORT` and the Makefile source list; reject a
   v3 build.
5. Bring up `DAP_Info`, `DAP_Connect` and `DAP_Transfer`, then IDCODE.
6. Validate with OpenOCD/pyOCD on a known target, then work through the
   investigation's complete acceptance matrix.

## Build and test entry points

- The default image remains `make -C Firmware BP_VERSION=V4` until the feature
  flag is wired.
- After the personality exists, the v4 CMSIS-DAP build is the opt-in variant;
  the default image and the AVRISP-MKII build remain separate.
- Native tests go under `Firmware/tests/`; the host validation commands are in
  the investigation.

## Completion

The build is complete when the investigation's acceptance matrix passes: the
full SWD debug/trace command set, OpenOCD/pyOCD/GDB, SWO, multi-drop,
Windows/Linux host validation and no regression to the default image. The
investigation is the source of truth; this page is only the starting point.
