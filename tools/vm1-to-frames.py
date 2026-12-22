#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-or-later
"""Strip the VM1 header and block padding: IN.vm1 OUT.bin [RIGHT.bin] -> bare streams of TRC frames.

The layout is taken from the header (docs/format.md, section 2); RIGHT.bin is for stereo files."""
import sys

d = open(sys.argv[1], "rb").read()
mode = d[0x24] if len(d) > 0x24 and d[0x24] in (0, 1, 8, 9, 10) else 2
size = (11, 18, 24)[mode & 7]
block = 528 if mode & 7 == 0 else 512
outs = [bytearray() for _ in sys.argv[2:]]
assert len(outs) == (2 if mode & 8 else 1)
unit = size * len(outs)
data = d[0x200:]
for b in range(0, len(data), block):
    part = data[b:b + block // unit * unit]
    for p in range(0, len(part) // unit * unit, size):
        outs[p // size % len(outs)] += part[p:p + size]
for name, o in zip(sys.argv[2:], outs):
    open(name, "wb").write(o)
