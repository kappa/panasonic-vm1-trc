#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-or-later
"""Wrap a bare stream of TRC frames in a VM1 container: [--right RIGHT.bin] FRAMES.bin OUT.vm1 [OUT.tkm].

The layout follows from the frames' type (docs/format.md, section 2); with --right the result is stereo.
The optional track index holds one record with the fields docs/format.md describes; it is written for
the mono high-rate layout only."""
import struct
import sys

args = sys.argv[1:]
chans = []
if args[0] == "--right":
    chans = [open(args[1], "rb").read()]
    args = args[2:]
src, dst = args[0], args[1]
frames = open(src, "rb").read()
chans.insert(0, frames)
rate = frames[0] >> 6
size = (11, 18, 24)[rate]
assert all(len(c) == len(frames) and len(c) % size == 0 and
           all(c[i] >> 6 == rate for i in range(0, len(c), size)) for c in chans)
block = 528 if rate == 0 else 512
unit = size * len(chans)
header = b"\x02\x00Panasonic SD Voice".ljust(0x1A, b"\0") + b"TRC".ljust(8, b"\0")
header += bytes([1, 0, rate + 8 * (len(chans) - 1), 0])
with open(dst, "wb") as out:
    out.write(header.ljust(0x200, b"\0"))
    used = 0
    for i in range(0, len(frames), size):
        if used + unit > block:
            out.write(b"\xff" * (block - used))
            used = 0
        for c in chans:
            out.write(c[i:i + size])
        used += unit
if len(args) > 2:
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
    open(args[2], "wb").write(rec)
