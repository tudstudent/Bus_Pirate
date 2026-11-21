# CMSIS-DAP v2 personality (starter)

**Status:** starter. No implementation is present yet.

This directory is the destination for the native CMSIS-DAP v2 personality on
the Bus Pirate v4. The complete build specification is
[`docs/dev/swd-cmsis-dap-investigation.md`](../../docs/dev/swd-cmsis-dap-investigation.md);
the branch overview is
[`docs/dev/swd-cmsis-dap-starter.md`](../../docs/dev/swd-cmsis-dap-starter.md).

## Planned contents

- `cmsis_dap.c` / `cmsis_dap.h` — personality entry, request loop, dispatch.
- `dap_config.h` — v4 pin, direction and timing configuration.
- `dap/` — the imported Free-DAP core, with upstream attribution.
- `swd_phy.c` / `swd_phy.h` — SWCLK/SWDIO timing and direction.
- `swo.c` / `swo.h` — SWO UART/Manchester capture and buffering.
- `usb_cmsis_dap.c` / `usb_cmsis_dap.h` — bulk endpoints, descriptors and
  re-enumeration.

Do not add code here until the USB personality and the DAP core import are
ready; the build flag and Makefile wiring belong to the same change.
