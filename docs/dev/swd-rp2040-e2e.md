# RP2040 SWD end-to-end validation

**Status:** bench procedure and results for the native CMSIS-DAP v2
personality.  The probe works with both OpenOCD and pyOCD; both can debug the
RP2040, pyOCD can program it, and current OpenOCD dev head can identify and
program its QSPI flash.  OpenOCD 0.12 can debug but cannot program this board.
The written MicroPython image also enumerated over target USB CDC and its REPL
answered.

## Scope

This page records the full target-side validation of
`feat/cmsis-dap-swd` on a Dollatek RP2040 board.  It covers:

- Bus Pirate v4 SWD image and CMSIS-DAP v2 entry;
- RP2040 multidrop SWD attach;
- both Cortex-M0+ cores;
- halt/resume, CPUID, SRAM, hardware breakpoint and `SYSRESETREQ`;
- flash dump, erase, write and read-back with pyOCD and OpenOCD;
- a real MicroPython image booting from the written flash;
- MicroPython USB CDC enumeration and a REPL command;
- restoring the original blank flash.

It does not claim SWO, nRESET wiring, electrical qualification or a second
target family.  The RP2040 board exposes only GND, 3V3, SWCLK and SWDIO; no
nRESET or SWO pad was available.

## Hardware

| Item | Value |
|---|---|
| Probe | Bus Pirate v4, PIC24FJ256GB106 |
| Probe image | `6c263e88`, V4 default image with CMSIS-DAP |
| Target | Dollatek RP2040, USB-powered |
| Wiring | BP `GND`-target `GND`, BP `CLK`-`SWCLK`, BP `MOSI`-`SWDIO` |
| Target power | target USB; Bus Pirate does not power the target |
| nRESET | not wired; the RP2040 config uses `SYSRESETREQ` |
| SWO | not exposed on this board |

The Bus Pirate `+3V3` pin is a reference only.  It was left unconnected
because the RP2040 board has its own regulator.

## Host tools

| Tool | Version | Use |
|---|---|---|
| OpenOCD 0.12.0 | 2023-01-14 build | debug, discovery, negative flash test |
| OpenOCD dev | `0.12.0+dev-snapshot (2026-12-05-15:10)` from `eda6152` | flash probe, dump, write, verify |
| pyOCD | 0.46.1 | discovery, debug, flash dump/write/read-back |
| Python | 3.13.7, pyserial 3.5, pyusb 1.3.1 | serial entry and UF2 helper |

## Building OpenOCD dev on Windows

The dev head is built in a separate clone so the installed 0.12 binary is not
replaced.

```sh
gh repo clone openocd-org/openocd C:/Users/jschl/dev/openocd-dev -- --depth 1
cd /c/Users/jschl/dev/openocd-dev
git submodule update --init --recursive
./bootstrap
./configure --prefix=/c/Users/jschl/dev/openocd-dev-install \
  --enable-cmsis-dap --enable-internal-jimtcl --enable-internal-libjaylink \
  --disable-ftdi --disable-capstone --disable-buspirate \
  --disable-doxygen-html --disable-doxygen-pdf --disable-werror
make -j$(nproc)
```

The build used MSYS2 MinGW64 with `mingw-w64-x86_64-toolchain`,
`mingw-w64-x86_64-libusb`, `mingw-w64-x86_64-hidapi`, `autoconf`, `automake`,
`libtool`, `pkgconf` and `dos2unix`.

`--disable-buspirate` is required on MinGW: the Bus Pirate serial driver
includes `termios.h`, which is not available there.  The CMSIS-DAP v2 bulk
driver is enabled and is the only adapter used here.

Run the dev binary with:

```sh
export PATH=/c/msys64/mingw64/bin:$PATH
./src/openocd.exe -s ./tcl ...
```

## Bus Pirate image and entry

The SWD image is part of the default V4 image; there is no separate build.

1. Enter the bootloader with `$` at `HiZ>`; the CDC device becomes
   `04D8:FAFF`.
2. Flash `Firmware/bpv4.hex` with `pirate-loader`.
3. The board returns as `04D8:FB00`; `i` reports `6c263e88`.
4. Send 20 NULs for `BBIO1`, then `0x0A`; the board becomes
   `04D8:FB01` (`Bus Pirate v4 CMSIS-DAP`).

The helper used for entry is the same sequence as
`Firmware/tests/cmsis_dap_battery.py --enter`.

## Test image and conversion

The target image was MicroPython v1.29.0 for the Raspberry Pi Pico:

```text
RPI_PICO-20260824-v1.29.0.uf2
```

The UF2 was converted to a flat binary with the test helper:

```sh
python Firmware/tests/cmsis_dap_uf2.py \
  RPI_PICO-20260824-v1.29.0.uf2 RPI_PICO-20260824-v1.29.0.bin
```

Result:

```text
base=0x10000000 size=340480 sha256=7ddec240b08086c06f35cafef3268bf36ab9102091aee6aa23fa1b1eeeeaa8bc
```

The helper validates the UF2 magic, family ID and payload bounds.  It is a
test program, not a production flasher.

## Procedure and results

### 1. OpenOCD 0.12 discovery and debug

```sh
openocd -f interface/cmsis-dap.cfg \
  -c "transport select swd" -c "adapter speed 1000" \
  -f target/rp2040.cfg \
  -c "init" -c "halt" -c "reg pc" -c "mdw 0xE000ED00 4" \
  -c "resume" -c "shutdown"
```

Result: probe found, both Cortex-M0+ cores detected, halt/resume and CPUID
reads pass.  `flash probe 0` fails:

```text
Error: Unknown flash device (ID 0x00184068)
```

### 2. pyOCD dump, write, read-back and boot

```sh
python -m pyocd commander -t rp2040 -M halt \
  -c "savemem 0x10000000 0x200000 current.bin"
python -m pyocd commander -t rp2040 -M halt \
  -c "loadmem 0x10000000 RPI_PICO-20260824-v1.29.0.bin" \
  -c "reset"
python -m pyocd commander -t rp2040 -M halt \
  -c "savemem 0x10000000 0x53200 readback.bin"
```

- Initial 2 MiB dump: all `0xFF` (blank).
- Write: 340,480 bytes.
- Source and read-back SHA-256:
  `7ddec240b08086c06f35cafef3268bf36ab9102091aee6aa23fa1b1eeeeaa8bc`.
- After reset, OpenOCD reads PC **`0x10032590`**, inside the written image.
- Flash words at `0x10000000`: `4b32b500 60582021 ...`.
- Target USB CDC: Windows enumerated `2E8A:0005` as **COM4**.
  `print("RP2040-USB-OK", 6*7)` returned `RP2040-USB-OK 42`.

### 3. OpenOCD dev flash probe, dump, write and verify

```sh
openocd -s /c/Users/jschl/dev/openocd-dev/tcl \
  -f interface/cmsis-dap.cfg \
  -c "transport select swd" -c "adapter speed 1000" \
  -f target/rp2040.cfg \
  -c "init" -c "halt" \
  -c "flash probe 0" \
  -c "dump_image dump.bin 0x10000000 0x53200" \
  -c "flash write_image erase image.bin 0x10000000 bin" \
  -c "verify_image image.bin 0x10000000 bin" \
  -c "reset" -c "shutdown"
```

Results:

- Flash identified as **Boya BY25Q128AS**, ID `0x184068`, **16 MiB** in 4096
  4 KiB sectors.
- Clean dump before `flash probe` matches the source hash exactly.
- `flash write_image erase` writes 340,480 bytes; `verify_image` passes.
- pyOCD read-back after the OpenOCD write matches the source hash exactly.

`dump_image` immediately after `flash probe 0` returned corrupted data on
this target.  Run the dump before the flash probe (or after a target reset)
for a valid XIP read.

### 4. Restore the original blank flash

The MicroPython USB CDC test was completed before the restore.  The written
region is erased and then written and verified as `0xFF`:

```sh
python -c "open('blank.bin','wb').write(b'\\xff'*0x54000)"

openocd -s /c/Users/jschl/dev/openocd-dev/tcl \
  -f interface/cmsis-dap.cfg \
  -c "transport select swd" -c "adapter speed 1000" \
  -f target/rp2040.cfg \
  -c "init" -c "halt" \
  -c "flash probe 0" \
  -c "flash write_image erase blank.bin 0x10000000 bin" \
  -c "verify_image blank.bin 0x10000000 bin" \
  -c "reset" -c "shutdown"
```

Result: `wrote 344064 bytes` and `verified 344064 bytes`; the RP2040 returned
to BOOTSEL as `2E8A:0003` (`RPI-RP2`).  The original flash was blank before
the test.

Do not use a post-reset XIP dump as the blank check on this board: with blank
flash the boot ROM leaves the XIP mapping unavailable, so `savemem` can read
`0x00`.  The flash-driver write/verify of the `0xFF` image is the reliable
check.

## Result summary

| Test | OpenOCD 0.12 | OpenOCD dev `eda6152` | pyOCD 0.46.1 |
|---|---|---|---|
| Probe discovery | PASS | PASS | PASS |
| Multidrop RP2040 | PASS | PASS | PASS |
| Both cores / CPUID | PASS | PASS | PASS |
| Halt/resume | PASS | PASS | PASS |
| SRAM read/write | PASS | PASS | PASS |
| Hardware breakpoint | PASS | PASS | PASS |
| `SYSRESETREQ` | PASS | PASS | PASS |
| QSPI flash identify | **FAIL** unknown ID | PASS Boya BY25Q128AS | PASS |
| Flash dump | n/a | PASS (before probe) | PASS |
| Flash write/verify | **FAIL** | PASS | PASS |
| Boot written image | n/a | PASS (PC in image) | PASS |
| Target USB CDC / REPL | n/a | n/a | PASS (`2E8A:0005` COM4, `RP2040-USB-OK 42`) |
| Restore blank | n/a | PASS | PASS |

## Reuse

- UF2 converter: `Firmware/tests/cmsis_dap_uf2.py`.
- No-target USB battery: `Firmware/tests/cmsis_dap_battery.py`.
- Native core tests: `python Firmware/tests/test_cmsis_dap.py`.
- Scope scripts: `Firmware/tests/cmsis_dap_scope_*.py` and
  `cmsis_dap_pattern_gen.py`.

The test image is not stored in the repository.  Download it from the
MicroPython RPI_PICO download page and run the converter; verify the SHA-256
before flashing.
