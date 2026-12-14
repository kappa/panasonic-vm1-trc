#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-or-later
"""Strip the VM1 header and block padding: IN.vm1 -> bare stream of 24-byte frames (TRC HQ layout)."""
import sys

src, dst = sys.argv[1], sys.argv[2]
data = open(src, "rb").read()[0x200:]
with open(dst, "wb") as out:
    for b in range(0, len(data), 512):
        block = data[b:b + 504]
        out.write(block[:len(block) // 24 * 24])
