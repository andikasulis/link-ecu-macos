#!/usr/bin/env python3
"""Smoke test cp210x-bridge with the read-only requests PCLink G4+ sends
during connect (observed in the bridge's debug log)."""
import os
import select
import sys
import termios
import time

PING = bytes([0x77])                                   # 'w' -> 24 01 00
IDENT = bytes([0x43])                                  # 'C' -> 46 bytes, starts 24 2b
BLOCK = bytes([0x44, 0x80, 0x4F, 0xDC, 0x16, 0xFB, 0xFD])  # 'D' read -> 1 + 5854 bytes


def read_exact(fd, n, timeout=5.0):
    buf = b""
    end = time.time() + timeout
    while len(buf) < n and time.time() < end:
        r, _, _ = select.select([fd], [], [], 0.2)
        if r:
            buf += os.read(fd, n - len(buf))
    return buf


def main(path):
    fd = os.open(path, os.O_RDWR | os.O_NOCTTY)
    attrs = termios.tcgetattr(fd)
    attrs[0] = attrs[1] = attrs[3] = 0                 # raw
    attrs[2] = termios.CS8 | termios.CREAD | termios.CLOCAL
    attrs[4] = attrs[5] = termios.B115200
    termios.tcsetattr(fd, termios.TCSANOW, attrs)
    termios.tcflush(fd, termios.TCIOFLUSH)
    ok = True

    os.write(fd, PING)
    r = read_exact(fd, 3)
    print("ping :", r.hex(" "), "OK" if r == b"\x24\x01\x00" else "FAIL")
    ok &= r == b"\x24\x01\x00"

    os.write(fd, IDENT)
    r = read_exact(fd, 46)
    print("ident:", len(r), "bytes", r[:12].hex(" "), "OK" if len(r) == 46 and r[:2] == b"\x24\x2b" else "FAIL")
    ok &= len(r) == 46

    for i in range(3):
        t0 = time.time()
        os.write(fd, BLOCK)
        r = read_exact(fd, 1 + 5854, timeout=10)
        dt = (time.time() - t0) * 1000
        good = len(r) == 5855 and r[0] == 0x24
        print(f"block {i + 1}: {len(r)} bytes in {dt:.0f} ms", "OK" if good else "FAIL")
        ok &= good
        if i == 0:
            first = r
        elif r != first:
            print("  block differs from first read: FAIL")
            ok = False

    extra = read_exact(fd, 1, timeout=0.5)
    print("leftover bytes:", len(extra), "OK" if not extra else "FAIL")
    ok &= not extra
    os.close(fd)
    print("RESULT:", "PASS" if ok else "FAIL")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1]))
