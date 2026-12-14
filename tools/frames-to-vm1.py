#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-or-later
"""Wrap a bare stream of 24-byte TRC frames in a VM1 container (HQ layout): FRAMES.bin OUT.vm1 [OUT.tkm].

The optional track index holds one record with the fields docs/format.md describes."""
import struct
import sys

src, dst = sys.argv[1], sys.argv[2]
frames = open(src, "rb").read()
assert len(frames) % 24 == 0 and all(frames[i] >> 6 == 2 for i in range(0, len(frames), 24))
header = b"\x02\x00Panasonic SD Voice".ljust(0x1A, b"\0") + b"TRC".ljust(8, b"\0") + bytes([1, 0, 2, 0])
with open(dst, "wb") as out:
    out.write(header.ljust(0x200, b"\0"))
    for b in range(0, len(frames), 504):
        block = frames[b:b + 504]
        out.write(block + (b"\xff" * 8 if len(block) == 504 else b""))
if len(sys.argv) > 3:
    n = len(frames) // 24
    size = len(frames) + n // 21 * 8
    rec = bytearray(1024)
    rec[0:4] = b"M4\0\1"
    rec[0x0A:0x0C] = b"\x04\x00"
    struct.pack_into(">I", rec, 0x0C, n * 160 * 1000 // 12000)
    rec[0x10:0x18] = bytes.fromhex("000f012800008045")
    rec[0x28:0x2C] = bytes.fromhex("00000200")
    rec[0x34:0x38] = bytes.fromhex("00000010")
    struct.pack_into(">I", rec, 0x40, size)
    rec[0x51:0x58] = bytes.fromhex("20261214120000")
    rec[0x100:0x107] = b"\1speech"
    open(sys.argv[3], "wb").write(rec)
