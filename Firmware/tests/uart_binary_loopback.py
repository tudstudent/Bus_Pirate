#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Loopback test for the Bus Pirate v4 binary UART path.

Wire MOSI (header pin 1) to MISO (pin 3), then run this script.  It enters the
binary UART mode, enables the 3.3 V pull-up feed and pull-ups, sets 9600 baud,
turns echo on, sends single bytes and checks that the loopback returns them.
It leaves with 0x00 (BBIO1) and 0x0F (terminal); it does not enter the one-way
0x0F bridge trap.

Example:
    python Firmware/tests/uart_binary_loopback.py --port COM6
"""
import argparse
import sys
import time

import serial


def read_quiet(ser, quiet=0.15, limit=1.0):
    """Read until the line has been quiet for `quiet` seconds."""
    end = time.time() + limit
    last = time.time()
    data = bytearray()
    while time.time() < end:
        chunk = ser.read(256)
        if chunk:
            data.extend(chunk)
            last = time.time()
        elif time.time() - last >= quiet:
            break
    return bytes(data)


def read_exact(ser, count, timeout=1.0):
    end = time.time() + timeout
    data = bytearray()
    while len(data) < count and time.time() < end:
        chunk = ser.read(count - len(data))
        if chunk:
            data.extend(chunk)
    return bytes(data)


def expect(label, got, want):
    if got.startswith(want):
        print(f"PASS {label}: {got[:len(want)].hex()}")
        return True
    print(f"FAIL {label}: got {got.hex()}, want {want.hex()}")
    return False


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--port", default="COM6")
    parser.add_argument("--baud", type=int, default=115200,
                        help="CDC port rate")
    parser.add_argument("--uart-baud", type=int, default=115200,
                        choices=(9600, 115200),
                        help="target UART rate")
    parser.add_argument("--pattern", default="55AA425A")
    args = parser.parse_args()

    try:
        ser = serial.Serial(args.port, args.baud, timeout=0.2,
                            write_timeout=1.0)
    except Exception as exc:  # noqa: BLE001
        print("open failed:", type(exc).__name__, exc)
        return 2

    ok = True
    try:
        ser.reset_input_buffer()
        ser.write(b"\x00" * 20)
        time.sleep(0.5)
        got = read_quiet(ser)
        print("binary:", got.decode("ascii", "replace").strip() or got.hex())
        if b"BBIO1" not in got:
            print("FAIL: did not enter BBIO1")
            return 3

        ser.reset_input_buffer()
        ser.write(b"\x03")
        got = ser.read(4)
        ok &= expect("enter UART", got, b"ART1")

        # v4: 3.3 V Vpu, then supply + pull-ups.
        ser.write(b"\x51")
        ok &= expect("Vpu 3.3V", ser.read(1), b"\x01")
        ser.write(b"\x4c")
        ok &= expect("supply + pull-ups", ser.read(1), b"\x01")

        # Preset the target UART baud (0x68 = 115200, 0x64 = 9600) and echo on.
        preset = 0x68 if args.uart_baud == 115200 else 0x64
        ser.write(bytes([preset]))
        ok &= expect(f"baud {args.uart_baud}", ser.read(1), b"\x01")
        ser.write(b"\x02")
        ok &= expect("echo on", ser.read(1), b"\x01")

        for byte in bytes.fromhex(args.pattern):
            ser.reset_input_buffer()
            ser.write(bytes([0x10, byte]))  # send one byte
            acks = ser.read(2)
            if acks != b"\x01\x01":
                print(f"FAIL command 0x10 {byte:02X}: acks {acks.hex()}")
                ok = False
                continue
            echoed = ser.read(1)
            if not echoed:
                echoed = read_quiet(ser, quiet=0.1, limit=0.5)
            if echoed[:1] == bytes([byte]):
                print(f"PASS loopback {byte:02X} -> {echoed[:1].hex()}")
            else:
                print(f"FAIL loopback {byte:02X}: got {echoed.hex()}")
                ok = False

        # One 16-byte bulk: 1 command ACK + 16 byte ACKs + 16 echoed bytes.
        bulk = bytes([0x55, 0xAA, 0x42, 0x5A, 0xA5, 0x3C, 0xC3, 0x0F,
                      0xF0, 0x11, 0x22, 0x33, 0x44, 0x66, 0x77, 0x88])
        ser.reset_input_buffer()
        ser.write(bytes([0x1F]) + bulk)
        response = read_exact(ser, 1 + len(bulk) + len(bulk))
        acks_ok = response[:1 + len(bulk)] == b"\x01" * (1 + len(bulk))
        echo_ok = response[1 + len(bulk):] == bulk
        print(f"{'PASS' if acks_ok and echo_ok else 'FAIL'} "
              f"bulk-16 loopback: acks={acks_ok} echo={echo_ok} "
              f"rx={response.hex()}")
        ok &= acks_ok and echo_ok

    finally:
        # Leave the UART command loop even if a check failed.
        try:
            ser.reset_input_buffer()
            ser.write(b"\x00")
            time.sleep(0.2)
            got = read_quiet(ser)
            print("leave UART:", got.decode("ascii", "replace").strip() or got.hex())
            ser.write(b"\x0f")
            time.sleep(0.4)
            got = read_quiet(ser)
            print("terminal:", got.decode("ascii", "replace").strip() or got.hex())
        except Exception as exc:  # noqa: BLE001
            print("leave failed:", type(exc).__name__, exc)
        ser.close()

    if not ok:
        print("Check the MOSI pin 1 to MISO pin 3 wire.  Pin 2 (CLK) is "
              "between them; a two-pin shunt on 1-2 connects MOSI to CLK and "
              "gives the same empty echo.  An SPI loopback (0x01, 0x51, 0x4C, "
              "0x10 0x55) that reads 0xFF means MISO is not connected.")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
