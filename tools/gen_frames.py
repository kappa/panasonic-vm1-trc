#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-or-later
"""Generate a stream of synthetic TRC frames (see docs/format.md for the bit allocation).

gen_frames.py --seed N --types 0,1,2,3,4 --count K [--fixed24] [--out-of-range P [--field F,...]] OUT.bin

Frame types come in random runs. Every field is inside its valid range unless --out-of-range P
is given: then a fraction P of the speech and SID frames gets one field outside it.
"""
import argparse
import random

SIZE = {0: 11, 1: 18, 2: 24, 3: 4, 4: 2}
LAG_MIN, LAG_MAX = 18, 143
N_POS4 = 4845   # C(20,4): positions of four pulses
N_POS3 = 1140   # C(20,3): positions of three pulses
N_SID = 26


class Bits:
    def __init__(self):
        self.v = self.n = 0

    def put(self, value, width):
        assert 0 <= value < 1 << width, (value, width)
        self.v = self.v << width | value
        self.n += width

    def bytes(self, size):
        assert self.n <= size * 8, (self.n, size)
        return (self.v << (size * 8 - self.n)).to_bytes(size, "big")


def lag_base(lag):
    return 140 if lag + 2 > 142 else max(lag - 1, LAG_MIN)


def lag_class(lags):
    if max(lags) > LAG_MAX:
        return "lag-high"
    return "lag-low" if min(lags) < LAG_MIN else None


def lags4(r, bad):
    """Lag fields of a four-subframe frame: 7 bits, 2, 4, 2."""
    want = bad if bad in ("lag-high", "lag-low") else None
    while True:
        l0, d1, d2, d3 = r.randint(0, 127), r.randint(0, 3), r.randint(0, 15), r.randint(0, 3)
        lag = l0 + 18
        lag2 = lag - d2 + 7
        if lag_class((lag, lag_base(lag) + d1, lag2, lag_base(lag2) + d3)) == want:
            return l0, d1, d2, d3


def frame(r, t, bad=None):
    b = Bits()
    if t == 4:
        b.put(0b111, 3)
        b.put(r.getrandbits(13), 13)
        return b.bytes(2)
    if t == 3:
        b.put(0b110, 3)
        for _ in range(3):
            b.put(r.getrandbits(7), 7)
        b.put(r.randint(N_SID, 31) if bad == "sid" else r.randrange(N_SID), 5)
        b.put(r.getrandbits(3), 3)
        return b.bytes(4)

    b.put(t, 2)
    for _ in range(3):
        b.put(r.getrandbits(7), 7)
    nsub = 2 if t == 0 else 4
    pos = [r.randrange(N_POS4) for _ in range(nsub)]
    if bad == "pos" and t != 0:
        pos[r.randrange(nsub)] = r.randint(N_POS4, 5119)

    if t == 0:
        want = bad if bad in ("lag-high", "lag-low") else None
        while True:
            l0, c = r.randint(0, 127), r.randint(0, 10)
            if bad == "pos":
                pos[r.randrange(2)] = r.randint(N_POS4, 5119)
            v = (pos[0] >> 8) * 209 + (pos[1] >> 8) * 11 + c
            if v < 4096 and lag_class((l0 + 18, l0 + 18 - c + 5)) == want:
                break
        b.put(l0, 7)
        b.put(v, 12)
    else:
        l0, d1, d2, d3 = lags4(r, bad)
        b.put(l0, 7)
        b.put(d1, 2)
        b.put(d2, 4)
        b.put(d3, 2)
    for _ in range(nsub):
        b.put(r.getrandbits(5), 5)   # adaptive codebook gain
        b.put(r.getrandbits(4), 4)   # amplitude

    if t == 0:
        for _ in range(2):
            b.put(r.getrandbits(2), 2)
        for _ in range(2):
            b.put(r.getrandbits(4), 4)
        for p in pos:
            b.put(p & 255, 8)
    elif t == 1:
        for _ in range(4):
            b.put(r.getrandbits(1), 1)
        for _ in range(4):
            b.put(r.getrandbits(4), 4)
        for p in pos:
            b.put(p & 1023, 10)
        for i in (0, 2):
            b.put(31 if bad == "radix" else (pos[i] >> 10) * 5 + (pos[i + 1] >> 10), 5)
    else:
        pos3 = [r.randrange(N_POS3) for _ in range(4)]
        if bad == "pos3":
            pos3[r.randrange(4)] = r.randint(N_POS3, 1151)
        for _ in range(4):
            b.put(r.getrandbits(4), 4)
            b.put(r.getrandbits(3), 3)
        for p, q in zip(pos, pos3):
            b.put(p & 1023, 10)
            b.put(q & 127, 7)
        for i in (0, 2):
            v = (pos3[i] >> 7) * 225 + (pos[i] >> 10) * 45 + (pos3[i + 1] >> 7) * 5 + (pos[i + 1] >> 10)
            b.put(r.randint(2025, 2047) if bad == "radix" else v, 11)
    return b.bytes(SIZE[t])


BAD = {0: ["lag-high", "lag-low", "pos"], 1: ["lag-high", "lag-low", "pos", "radix"],
       2: ["lag-high", "lag-low", "pos", "pos3", "radix"], 3: ["sid"], 4: [None]}


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("--types", default="2")
    ap.add_argument("--count", type=int, default=1000)
    ap.add_argument("--fixed24", action="store_true", help="put every frame in a 24-byte slot")
    ap.add_argument("--out-of-range", type=float, default=0.0, metavar="P")
    ap.add_argument("--field", help="with --out-of-range: only these fields, comma separated (lag-high lag-low pos pos3 radix sid)")
    ap.add_argument("out")
    a = ap.parse_args()

    r = random.Random(a.seed)
    types = [int(t) for t in a.types.split(",")]
    with open(a.out, "wb") as f:
        n = 0
        while n < a.count:
            t = r.choice(types)
            for _ in range(min(r.randint(1, 30) if len(types) > 1 else a.count, a.count - n)):
                bad = None
                if r.random() < a.out_of_range:
                    choices = [x for x in BAD[t] if not a.field or x in a.field.split(",")]
                    bad = r.choice(choices) if choices else None
                fr = frame(r, t, bad)
                if a.fixed24:
                    fr += bytes(r.getrandbits(8) for _ in range(24 - len(fr)))
                f.write(fr)
                n += 1


if __name__ == "__main__":
    main()
