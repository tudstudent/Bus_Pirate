# CMSIS-DAP v2 personality

**Status:** USB transport and personality entry implemented; hardware
validation pending.  The SWD command/electrical layer is supplied by the DAP
core port.

This directory contains the native CMSIS-DAP v2 personality for the Bus Pirate
v4.  The complete build specification is
[`docs/dev/swd-cmsis-dap-investigation.md`](../../docs/dev/swd-cmsis-dap-investigation.md);
the user-facing page is
[`docs/programmers/cmsis_dap/README.md`](../../docs/programmers/cmsis_dap/README.md).

## Contents

- `cmsis_dap.c` / `cmsis_dap.h` — personality entry, request framing and the
  `dap_core_init()` / `dap_core_process()` interface.
- `usb_cmsis_dap.c` / `usb_cmsis_dap.h` — vendor-class descriptors, EP2 bulk
  endpoints, re-enumeration and packet transport.
- `dap/` — the imported Free-DAP core, with upstream attribution.
- `dap_config.h` — v4 pin, direction and timing configuration (DAP core port).
- `dap_core.c` / `dap_core.h` — the DAP core adapter (DAP core port).
- `dap_queue.c` / `dap_queue.h` — queued/atomic command support (DAP core port).

The default v4 and v3 images do not compile this directory.  The opt-in build
is selected with `CMSIS_DAP=1`; see the user-facing page for the command,
wiring and host setup.
