# Licensing

This directory contains components under different licenses.  The SPDX header
on each source file is authoritative.

## SWD core — GPL-3.0-only

`dap_core.c/.h`, `dap_queue.c/.h`, `dap_internal.h`, `dap_config.h`,
`cmsis_dap.c/.h`, and the CMSIS-DAP tests under `Firmware/tests/`.

Full text: `COPYING.GPLv3`.

## BP-added USB/build and integration — Apache-2.0

`usb_cmsis_dap.c/.h`, `dap/dap_build.c`, and the CMSIS-DAP integration
snippets added to existing Bus Pirate files: the `0x0A` entry in
`protocol_binary/binary_io.c`, the feature switch and comments in
`configuration.h`, the personality hook in `core_usb/cdc.c`, and the
Makefile/project entries.

Full text: `LICENSE`.

## Free-DAP — BSD-3-Clause

`dap/dap.c` and `dap/dap.h`, imported unmodified.  Full text: `dap/LICENSE`.

## Existing components

- AVRISP-MKII/LUFA pattern: MIT-style permissive,
  `docs/programmers/avrisp/license.md`.
- Bus Pirate v4 USB stack: CC BY 3.0, see the `core_usb/` headers.
- Bus Pirate base firmware: CC0 where noted in the file headers.
- v3/v4 bootloaders: GPL, separate images and not part of this personality.

## Compatibility note

Creative Commons lists CC BY 4.0 as GPLv3-compatible; **CC BY 3.0 is not on
that compatibility list**.  A combined firmware image containing the GPLv3
core and the existing CC BY 3.0 v4 USB stack should be reviewed before
distribution, or the USB stack license must be resolved.  Keeping the SWD core
Apache-2.0 avoids this issue.

## GPLv3 image status

Rebuilding the same sources does **not** make the image GPLv3-clean: the
blocker is the license of the existing CC BY 3.0 v4 USB stack, not the build.
To make the combined image GPLv3-clean, replace or relicense that USB stack
(or obtain permission from its copyright holder).  This is a backlog item and
does not block local building or testing.

