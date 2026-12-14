#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-or-later
"""Wrap a bare stream of 24-byte TRC frames in a VM1 container (HQ layout): FRAMES.bin -> OUT.vm1."""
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
