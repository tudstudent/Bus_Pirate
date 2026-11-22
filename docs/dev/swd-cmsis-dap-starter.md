# CMSIS-DAP v2 / SWD — starter branch

**Status:** core and USB personality implemented. This branch contains the
design base, the complete build investigation, the v4 Free-DAP configuration,
the two-function DAP wrapper, the v2.1 atomic-command layer, the host-native
conformance harness and the v4 USB bulk personality with its opt-in build.
Hardware validation is pending.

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
  `dap_queue.c/h`, `cmsis_dap.c/h`, `usb_cmsis_dap.c/h` and the imported
  Free-DAP core. See its
  [README](../../Firmware/programmer_cmsis_dap/README.md) for the pin map,
  clock scaling, atomic-command and USB framing.
- `Firmware/tests/test_cmsis_dap.py` — host-native core conformance tests with
  a simulated SWD target.
- `docs/programmers/cmsis_dap/README.md` — build, wiring and host setup.
- The build flag is `CMSIS_DAP=1`; the default v4 image is unchanged, and no
  hardware validation has been performed.

## Next steps

1. Measure SWCLK/SWDIO timing and the real clock ceiling on the v4.
2. Validate the final USB descriptors and one-packet EP2 request/response
   framing.
3. Run OpenOCD and pyOCD against the RP2040 multi-drop target and the STM32
   single-drop targets.
4. Add and validate the SWO trace layer.
5. Work through the investigation's complete acceptance matrix.

## Build and test entry points

- Default image: `make -C Firmware BP_VERSION=V4`.
- CMSIS-DAP variant: `make -C Firmware BP_VERSION=V4 CMSIS_DAP=1`
  (`bpv4-cmsis-dap.hex`); the default image and the AVRISP-MKII build remain
  separate.
- Native tests: `python Firmware/tests/test_cmsis_dap.py`; the host
  validation commands are in the investigation.

## Completion

The build is complete when the investigation's acceptance matrix passes: the
full SWD debug/trace command set, OpenOCD/pyOCD/GDB, SWO, multi-drop,
Windows/Linux host validation and no regression to the default image. The
investigation is the source of truth; this page is only the starting point.
