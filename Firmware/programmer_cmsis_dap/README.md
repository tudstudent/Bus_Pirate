# CMSIS-DAP v2 personality

**Status:** SWD core implemented and host-tested.  The USB bulk personality,
descriptors, re-enumeration and Makefile integration belong to the separate
USB change.  No hardware validation has been performed.

This directory is the native CMSIS-DAP v2 personality for the Bus Pirate v4.
The complete build specification is
[`docs/dev/swd-cmsis-dap-investigation.md`](../../docs/dev/swd-cmsis-dap-investigation.md);
the branch overview is
[`docs/dev/swd-cmsis-dap-starter.md`](../../docs/dev/swd-cmsis-dap-starter.md).

## Files

| File | Responsibility |
|---|---|
| `dap/` | Imported Free-DAP core (`dap.c`, `dap.h`), kept unmodified |
| `dap_config.h` | v4 pin map, Free-DAP configuration, inline SWD physical layer |
| `dap_core.c` / `dap_core.h` | Two-function public wrapper around Free-DAP |
| `dap_internal.h` | Private command shim shared with the atomic-command layer |
| `dap_queue.c` / `dap_queue.h` | CMSIS-DAP v2.1 `DAP_QueueCommands` and `DAP_ExecuteCommands` |

The PHY stays inline in `dap_config.h`; it is small enough that a separate
`swd_phy.c` would add no value.

## Public interface

```c
int dap_core_init(void);
int dap_core_process(const uint8_t *req, int req_len,
                     uint8_t *resp, int resp_max);
```

`dap_core_process()` returns the number of response bytes, `0` for a
`DAP_TransferAbort` with nothing queued (Free-DAP's no-response convention),
or `-1` for invalid arguments or an unusable response buffer.  The transport
owns USB packet framing and must supply a response buffer large enough for a
queued block plus its own response.

## Pin map

| Signal | Bus Pirate pin | PIC24FJ256GB106 pin |
|---|---|---|
| SWCLK | CLK | RD2 |
| SWDIO | MOSI | RD1 |
| nRESET | AUX | RD5 |
| SWO | MISO | RD3 (input) |

AUX is used for nRESET rather than CS because AUX is the conventional Bus
Pirate side signal and CS is not otherwise needed by SWD.  All outputs are
push-pull and are driven through the `LATx` latch aliases.  SWO is configured
as an input and exposed for the future trace layer; this core does not capture
trace.

## Clock configuration

Free-DAP stores the requested SWD frequency in a plain `int`, which is 16 bits
on XC16.  The wrapper scales `DAP_SWJ_Clock` by 32 and the delay constant is
compensated so the requested rate remains the actual target; the default
scaled value (31250) corresponds to about 1 MHz.  `DAP_Delay` and the
`DAP_SWJ_Pins` wait are handled by the wrapper with `bp_delay_ms()` so they are
not affected by the clock scaling.  All constants are in the
`BP_CMSIS_DAP_TIMING_*` block in `dap_config.h`.

Timing is a conservative starting point, not a calibration.  The requested SWD
rate, pulse widths and the real ceiling are bench-pending.

## Atomic commands

`DAP_ExecuteCommands` (0x7F) executes its concatenated request list atomically
and answers with `[0x7F, count, responses...]`.

`DAP_QueueCommands` (0x7E) appends up to 32 commands / 256 raw request bytes
and acknowledges each queue packet with `[0x7F, 0]`.  The queue executes when a
non-queue request arrives: that response starts with the queued
`[0x7F, count, responses...]` block and then carries the response to the new
request.  This keeps one fixed request/response exchange per USB transfer while
still providing the v2.1 queue-then-commit ordering.  The atomic-command
capability bit is reported in `DAP_Info(Capabilities)`.

## Tests

The host-native harness is at `Firmware/tests/test_cmsis_dap.py`.  It compiles
the production `dap.c`, `dap_core.c`, `dap_queue.c` against a mock
`dap_config.h`, drives a simulated SWD target, and covers DAP_Info, Connect,
TransferConfigure, DP IDCODE, AP memory, TransferBlock, WriteABORT,
SWJ_Sequence, SWD_Sequence line reset/TARGETSEL, SWJ_Pins, the clock path and
queued execution:

```
python Firmware/tests/test_cmsis_dap.py
```

The core translation units are also compile-checked for the PIC24 with XC16
2.10 using the project include set.  The remaining XC16 warnings are inside
upstream `dap.c`: `1 << 16` in the unused JTAG abort enum and `1 << 30` in the
`dap_clock_test()` diagnostic.  JTAG is compiled out and `dap_clock_test()` is
not part of the personality, so neither warning affects the SWD build.

## Not done here

- USB bulk endpoints, descriptors, re-enumeration and Makefile wiring.
- SWO capture and Manchester/UART trace.
- Any hardware timing, signal-integrity or real-target validation.
- OpenOCD/pyOCD/GDB sessions, multi-drop hardware validation and regression of
  the default image and AVRISP-MKII build.
