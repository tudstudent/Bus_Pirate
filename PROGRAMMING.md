# Programming and protocol support

Working reference for the Bus Pirate v4 firmware.  It separates what is
implemented, what has been verified on real silicon, what is a host-tool path,
and what is only planned.  It is not a release promise.

**Scope:** target programming/debugging and the host protocols around it.
USB personalities are v4-only; the v3 build is build-only and has no USB device
port.

## How to read this

- **Implemented** — code is in the default v4 image.
- **Verified** — exercised on real silicon in this release.
- **Bit engine** — the Bus Pirate clocks the target; the host supplies the
  erase/program/verify algorithm and the part database.
- **Host tool** — external software; version and platform matter.
- **Planned** — not implemented.
- **Not practical** — the v4 hardware or bit-banged timing cannot support it.

## Current matrix

| Target / protocol | Method | State | Host path | Notes |
|---|---|---|---|---|
| AVR ISP | AVRISP-MKII | Implemented | `avrdude -c avrispmkII` | ATtiny/ATmega; target is externally powered; no HVPP |
| AVR PDI | AVRISP-MKII | Implemented, part coverage unverified | `avrdude` | XMEGA; the **XM64** is the next PDI test; PDI clock keep-alive |
| AVR TPI | AVRISP-MKII | Implemented, **unverified on silicon** | `avrdude` | ATtiny4/5/9/10; 5 V target supply; no physical TPI target tested yet |
| AVR JTAG | — | Not supported | — | Obsolete for current AVRs; use ISP/PDI/TPI/UPDI |
| AVR UPDI | — | Planned | `pyupdi`/`avrdude` | SerialUPDI over UART is the cheap route; dedicated UPDI is the alternative |
| PIC ICSP | PIC bit engine | Implemented; host algorithm required | `picprog` | PIC10/12/16 6b/14b; PIC18/PIC24/dsPIC binary engines; no part database; PIC32 not covered |
| ARM SWD | CMSIS-DAP v2 | Implemented, no-target verified | pyOCD, OpenOCD | Target IDCODE/DP/AP/flash tests await an ARM target |
| ARM JTAG | OpenOCD adapter | Host-supported | OpenOCD | BP is the JTAG transport; target support is OpenOCD's |
| RISC-V / ESP32 JTAG | OpenOCD adapter | Host-supported, not bench-verified here | OpenOCD | Same JTAG transport; speed is the limitation |
| FPGA / CPLD | JTAG, SVF/XSVF | Implemented | OpenOCD, XSVF player | XSVF is a dedicated mode |
| MSP430 BSL | UART | Planned | `msp430-bsl`, MSP430Flasher | Easiest MSP430 route; needs TEST/RST |
| MSP430 SBW | 2-wire | Planned | `mspdebug` backend | Medium-high effort; good for small 2-wire parts |
| MSP430 JTAG | 4-wire | Planned | `mspdebug`/UrJTAG | High effort; more pins; OpenOCD is not an MSP430 debugger |
| STM8 SWIM | 1-wire | Planned | `stm8flash`-class host | Niche |
| SPI NOR flash / BIOS | SPI | Raw SPI implemented; flashrom compatibility unverified | flashrom `buspirate_spi` | See the flashrom note below |
| I2C/SPI EEPROM/flash | I2C/SPI | Raw buses implemented | vendor tools / flashrom | No part database in the BP |
| SD/MMC | SPI mode | Raw SPI; no dedicated mode | host tool | Dedicated SD mode is a possible later feature |
| UART console / BIOS | UART | Implemented | terminal or binary bridge | TX = MOSI, RX = MISO; 3.3 V |
| UART bridge | binary UART `0x0F` | Implemented; one-way trap | custom script | See the UART bridge section |
| 1-Wire, I2C, SPI, raw 2/3-wire | terminal/binary | Implemented | `bp` host tool | General bus access, not target programming |
| SUMP logic analyser | binary SUMP | Implemented | PulseView/sigrok | Separate from programming |

## AVR

- AVRISP-MKII is the USB HID personality on entry `0x08`; it re-enumerates as
  `AVRISP mkII`.
- ISP, PDI (XMEGA) and TPI (tinyAVR) are implemented.  **TPI has not been
  verified on a physical part**; the XM64 is an XMEGA (PDI), not a TPI target.
  An ATtiny4/5/9/10 is the missing TPI target.
- **No high-voltage programming** (HVPP/HVSP).  No AVR JTAG over this
  personality.  The target is externally powered.
- AVR UPDI (new ATtiny/ATmega0) is not implemented.  SerialUPDI over the UART
  bridge is the low-effort route; a dedicated UPDI mode is the alternative.
- Host: `avrdude -c avrispmkII -P usb`.  The serial/STK500 route is a second
  entry; see [the AVRISP docs](docs/programmers/avrisp/README.md).

## PIC

- PIC mode is an **ICSP bit engine**, not a stand-alone programmer.  The
  terminal `[`/`]`/`(1)` operations and the `PIC1` binary loop clock the host's
  sequence.  Erase/program/verify and the part database belong to `picprog` or
  the host script.
- Covered: PIC10/12/16 (6b/14b), PIC18 (4b/16b, binary), PIC24/dsPIC
  (24-bit, binary/raw wire).  PIC32 is not covered.
- HVPP needs an external VPP adapter (6-13 V); LVPP works at the target VDD.
  The Bus Pirate does not generate 12 V.
- See [the PIC docs](docs/programmers/pic/README.md).

## ARM SWD and JTAG

- SWD is the CMSIS-DAP v2 personality on entry `0x0A`; see
  [the CMSIS-DAP docs](docs/programmers/cmsis_dap/README.md) and
  [the no-target battery](docs/dev/swd-test-battery.md).
- Verified without a target: identity, commands, sequences, no-ACK transfers,
  clock sweep, line reset, JTAG-to-SWD, dormant, TARGETSEL, nRESET pulse.
- Pending: real IDCODE, DP/AP access, ACK/WAIT/FAULT, flash, breakpoints,
  multi-drop, SWO, OpenOCD/pyOCD/GDB sessions.
- JTAG is the existing OpenOCD/XSVF path, not a separate USB personality.
  OpenOCD supports many ARM/MIPS/RISC-V/FPGA targets; the BP is the transport.

## MSP430

Three routes, in increasing effort:

1. **BSL over UART** — the easiest.  Use `msp430-bsl`/MSP430Flasher with the
   UART bridge; TEST and RST come from DTR/RTS or AUX pins.  Most MSP430s with
   an enabled BSL can be programmed this way.  Some locked/BSL-disabled parts
   still need SBW or JTAG.
2. **Spy-Bi-Wire (SBW)** — two wires (TEST/SBWTCK and RST/SBWTDIO), bit-banged.
   This is the natural small-MSP430 debug path.  It needs a dedicated
   personality and a `mspdebug`-side backend; OpenOCD is not an MSP430
   debugger.
3. **4-wire JTAG** — TCK/TMS/TDI/TDO plus TEST/RST.  More pins and more host
   work.  Same host-tool gap as SBW.

Voltage: 3.3 V parts are direct.  1.8 V/2.5 V parts need level shifting.  Do
not power the target from the BP beyond low current.

## SPI flash and BIOS

Upstream flashrom has a **`buspirate_spi`** programmer.  It is the **classic
v2/v3/v4 serial protocol**, not a native Bus Pirate 5 driver; the BP5 presents
a legacy 2.5 emulation for flashrom.  On the v4 the binary SPI protocol is
present, but community reports show v4 initialization/parity problems, and our
v9.0 image is **unverified**.  Do not promise flashrom on v4 until it is tested.

Options, in order:

1. Validate `flashrom -p buspirate_spi:dev=COMx` on our v4 image with a known
   3.3 V SPI NOR part.  If it works, document the recipe.
2. If it fails, fix the v4 binary SPI responses to match flashrom, patch
   flashrom, or add a **dedicated SPI flash personality** (JEDEC ID, SFDP,
   read/write/erase, status/block protect, 3/4-byte addressing).
3. QSPI/OSPI for modern BIOS is a later hardware/pin and host-support project.

Voltage and topology:

- Modern BIOS is **SPI NOR**; 3.3 V parts can connect directly.
- **1.8 V BIOS chips need a 1.8 V adapter**.  Do not connect them to the 3.3 V
  header directly.
- **LPC/FWH/eSPI** (older Intel/AMD BIOS) is 33-66 MHz; not practical on the
  v4.  Do not promise it.
- Raw SPI/I2C EEPROM and flash access already works with the BP as a bus
  master; the host owns the chip algorithm.

## UART bridge and BIOS console

### What exists now

- Full-duplex UART: **TX = MOSI (header pin 1)**, **RX = MISO (pin 3)**, GND.
- The binary UART mode (`BBIO1` `0x03`, `ART1`) has a **transparent bridge**
  on `0x0F`.  It forwards the low 8 data bits between USB and the UART pins.
- The bridge is a **one-way trap**: after `0x0F` the UART command loop stops
  acting on commands.  On v4, press **NORMAL** to return to `ART1`, then send
  `0x00` to leave.  On v3 only a hardware reset leaves it.
- There is **no DTR/RTS mapping** and no raw CDC COM-port personality yet.

### Test the current USB↔UART path without new firmware

The safest test uses the UART echo path and **does not enter the one-way
bridge**:

1. Jumper **MOSI (pin 1) ↔ MISO (pin 3)**.
2. Open the CDC port at 115200.
3. Enter binary mode with 20 × `0x00`; expect `BBIO1`.
4. `0x03` → `ART1`; `0x51` → 3.3 V Vpu; `0x4C` → supply + pull-ups;
   `0x68` → 115200 (or `0x64` → 9600); `0x02` → echo on.
5. For each test byte, send `0x10 <byte>`; expect the two `0x01` ACKs and the
   echoed byte.  `0x10` is the one-byte bulk command.
6. `0x00` → `BBIO1`; `0x0F` → terminal.

This proves the CDC bulk path, the UART transmitter, the loopback receiver and
the echo path.  It needs no target and no stack change.  The companion script
is `Firmware/tests/uart_binary_loopback.py`; it defaults to 115200 and also
accepts `--uart-baud 9600`.

Status on 2026-11-22: **PASS on `aef50fcb` with a wire from pin 1 to pin 3**:

- At **9600 and 115200**, the single-byte loopback returned `55`, `AA`, `42`
  and `5A` exactly.
- At **9600 and 115200**, a 16-byte bulk (`0x1F`) returned the 17 ACKs and the
  exact 16-byte echo.
- Vpu 3.3 V and pull-ups were enabled; echo was on; the test left with `0x00`
  and `0x0F` and returned to `HiZ>` without a NORMAL press.

The first attempt used a shunt on 1-2 (MOSI-CLK) and read `0xFF`; the SPI
loopback check below distinguishes that wiring error.  Pin 1 is MOSI and pin 3
is MISO, with pin 2 (CLK) between them.

A quick wiring check that does not need the UART: `20 × 0x00` → `BBIO1`,
`0x01` → `SPI1`, `0x51` (Vpu 3.3 V), `0x4C` (power + pull-ups), then
`0x10 0x55`.  The reply is `0x01 0x55` when pin 1 is wired to pin 3; it is
`0x01 0xFF` when MISO is still floating.  Leave with `0x00`, then `0x0F`.

The one-way bridge test is the same until `0x0F`; then send raw bytes, verify
the loopback, and press **NORMAL** to leave.  Use it only when the button is
reachable.

### What the current USB stack can do

The CDC ACM stack already handles the important control requests:

- `SET_LINE_CODING` stores the seven-byte line coding as metadata.  It does not
  currently apply it to the hardware UART.
- `SET_CONTROL_LINE_STATE` validates and ACKs the DTR/RTS bits, but **discards
  them**.  A test on the current image toggled all four DTR/RTS combinations:
  the `v` pin table stayed unchanged (AUX/AUX1/AUX2/CS all input/low).
- The CDC bulk endpoints and the UART are already bridged by the binary UART
  path.  The loopback above proves the **USB-CDC ↔ UART data path at 9600 and
  115200** on the current stack.

A **raw bridge personality** can therefore be built on the **current stack**:

- Reuse the existing CDC ACM endpoints and COM port.
- Stop the terminal menu and run a raw byte pump between CDC bulk and UART.
- Read the stored `SET_LINE_CODING` and apply baud/format to the UART, or use a
  fixed rate.
- Store the DTR/RTS bits and map them to AUX/AUX1 (proposal: DTR → AUX,
  RTS → AUX1).
- Exit on a control-line sequence, a vendor request, or an idle budget instead
  of the NORMAL button.

**No USB stack upgrade is required for this single-purpose bridge.**  The
deferred stack work is for two different things:

- **Licensing:** the existing v4 USB stack is CC BY 3.0; a GPLv3-clean combined
  image needs a replacement.  This is independent of whether the bridge works.
- **Composite/multi-function:** running the terminal and the raw bridge at the
  same time, or exposing multiple CDC interfaces, needs descriptor/stack work.
  A single bridge personality can switch the existing CDC between modes.

### Convenience gaps

- Entry is a BBIO command sequence, not a normal COM-port open.
- The bridge is one-way and exits only with NORMAL on v4.
- DTR/RTS are ignored.
- `SET_LINE_CODING` is not applied.
- 3.3 V outputs; 5 V CMOS needs a level shifter (5 V inputs are safe).  1.8 V
  needs a shifter.
- No hardware flow control; DTR/RTS are GPIO for reset/boot, not RTS/CTS.

## Roadmap

| Priority | Item | Unlocks | Effort |
|---|---|---|---|
| P0 | Raw USB-CDC UART bridge; store/apply line coding; map DTR/RTS; clean exit | BIOS/UEFI console, ESP32/ESP8266, STM32 bootloader, Arduino, MSP430 BSL, SerialUPDI | Low — the binary data path is verified; the remaining work is the personality/convenience layer |
| P1 | SPI NOR flash validation; flashrom or dedicated personality | BIOS/firmware flash | Low-medium |
| P1 | MSP430 BSL over the UART bridge | MSP430 flash | Low after P0 |
| P2 | AVR UPDI (SerialUPDI or dedicated) | New ATtiny/ATmega0 | Medium |
| P2 | MSP430 SBW | 2-wire MSP430 debug | Medium-high |
| P3 | MSP430 JTAG, STM8 SWIM, SD/MMC, QSPI/OSPI, SWO | Niche programming, storage, modern BIOS, trace | Medium-high |
| No | LPC/FWH/eSPI BIOS, NAND/eMMC, I3C, cJTAG, high-voltage without an adapter | 33-66 MHz or parallel/high-speed | Not practical |

## Test hardware

| Hardware | Validates | Status |
|---|---|---|
| XM64 (XMEGA) | AVR PDI | Available; next PDI test |
| ATtiny4/5/9/10 | AVR TPI | Needed; no physical TPI target yet |
| ATmega (any ISP part) | AVR ISP | Needed if not already covered |
| PIC10/12/16/18/24 board | PIC ICSP | Needed; HVPP adapter for HVPP parts |
| RP2040 or STM32 | ARM SWD | Not arrived |
| MSP430 (3.3 V) | BSL/SBW/JTAG | Not available |
| 3.3 V SPI NOR (W25Q/MX25L class) | flashrom / SPI flash | Needed |
| 1.8 V SPI NOR + adapter | 1.8 V BIOS | Needed |
| Jumper MOSI↔MISO | UART loopback | PASS at 9600 and 115200, including a 16-byte bulk |
| 3.3 V USB-UART adapter / ESP32 / STM32 | Raw bridge, DTR/RTS | Adapter or target needed |

## Constraints

- **Flash:** current v4 image uses about 98.8 KB of 252 KB program flash (39%).
- **RAM:** about 13.0 KB of 16 KB data memory (79%), plus a 3.38 KB stack.  New
  features must be RAM-frugal; a UART ring buffer is cheap, a large SWO buffer
  or a PICkit emulation is not.
- **Voltage:** 3.3 V outputs; inputs are 5 V safe.  5 V CMOS and 1.8 V targets
  need level shifting.  HVPP/HVSP needs an external 12 V adapter.
- **One personality at a time** is the current model; the CDC is either the
  terminal or a bridge.  Composite operation is a stack project.
- **v3 is build-only**; new USB personalities are v4 work.
- **Licensing:** per-component split; no public release until approved.  The
  GPLv3-clean USB-stack replacement is an open item.

## Open decisions

- UART bridge: keep the same CDC VID/PID/product string (same COM port) or
  re-enumerate as a distinct "Bus Pirate UART" device?
- DTR/RTS mapping: AUX + AUX1, or CS + AUX2?  ESP32 auto-reset and MSP430 BSL
  need different circuits.
- Bridge exit: DTR/RTS sequence, vendor request, idle budget, or NORMAL
  fallback?
- SPI flash: fix the v4 binary SPI for flashrom, or build a dedicated
  personality/host tool?
- MSP430: BSL first, then SBW?  Is JTAG worth the pin/host cost?
- AVR UPDI: SerialUPDI over the UART bridge, or a dedicated UPDI physical
  layer?
- Test hardware purchase order: SPI NOR, ATtiny, MSP430, RP2040/STM32.

## References

- [AVRISP-MKII](docs/programmers/avrisp/README.md)
- [PIC ICSP](docs/programmers/pic/README.md)
- [CMSIS-DAP SWD](docs/programmers/cmsis_dap/README.md)
- [SWD no-target battery](docs/dev/swd-test-battery.md)
- [UART binary mode](docs/protocol/uart/binary.md)
- [Binary protocol](docs/protocol/binary/README.md)
- [UART wiring](docs/protocol/uart/wiring.md)
- [Build pipeline open items](../build_pipeline/INDEX.md)
