#!/bin/sh
# SPDX-License-Identifier: LGPL-2.1-or-later
# Regenerate tests/vectors/*.bin. Afterwards: tests/oracle-check.sh update-expected (needs trc.dll).
set -eu
cd "$(dirname "$0")/.."
G=tools/gen_frames.py; V=tests/vectors; T=$(mktemp -d)
$G --seed 1 --types 2 --count 2000 $V/t2.bin
$G --seed 2 --types 0 --count 2000 $V/t0.bin
$G --seed 3 --types 1 --count 2000 $V/t1.bin
$G --seed 4 --types 2,3 --count 2500 $V/t3mix.bin
$G --seed 5 --types 0,1,2,3,4 --count 3000 $V/mix.bin
$G --seed 6 --types 0,1,3,4 --count 2000 --fixed24 $V/fixed24.bin
# out-of-range fields that the original decodes in a defined way
$G --seed 7 --types 0,1,2,3,4 --count 1700 --out-of-range 0.1 --field lag-low,pos,pos3,radix $T/a
$G --seed 10 --types 0 --count 300 --out-of-range 0.3 --field pos $T/b
cat $T/a $T/b > $V/oor-defined.bin
# all kinds, including those this decoder has to limit
$G --seed 8 --types 0,1,2,3,4 --count 1300 --out-of-range 0.1 $T/a
$G --seed 9 --types 2 --count 200 --out-of-range 0.3 --field lag-high $T/b
cat $T/a $T/b > $V/oor.bin
rm -r "$T"
# lsp-low.bin is hand-made: three frames after which the lowest LSP frequency is negative
