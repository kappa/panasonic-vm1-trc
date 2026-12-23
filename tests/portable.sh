#!/bin/sh
# SPDX-License-Identifier: LGPL-2.1-or-later
# Build trcdec and compare its decodes with tests/expected.md5. Needs sh, a C99 compiler and md5sum or md5.
#   CC CFLAGS LDFLAGS  compiler and flags                (cc, -O2, none)
#   RUN                prefix that runs a built program  (wine, qemu-s390x-static; none)
#   EXE                suffix of programs                (.exe; none)
#   OUT                build and scratch directory       (build/port/native)
#   BUILD_ONLY=1       compile and link, run nothing
#   PREBUILT=1         use the programs already in OUT
#   EXPECTED           checksum file                     (tests/expected.md5)
# Exit: 0 all passed, 1 a check failed, 2 could not build or run the checks.
set -u
CDPATH=
cd -- "$(dirname -- "$0")/.." || exit 2
: "${CC:=cc}" "${CFLAGS:=-O2}" "${LDFLAGS:=}" "${RUN:=}" "${EXE:=}" "${OUT:=build/port/native}"
: "${EXPECTED:=tests/expected.md5}"
V=tests/vectors
dec="$OUT/trcdec$EXE"
raw="$OUT/trcraw$EXE"

if [ -z "${PREBUILT:-}" ]; then
  mkdir -p "$OUT" || exit 2
  codec="src/trc.c src/trc_tables.c"
  # shellcheck disable=SC2086
  if ! $CC $CFLAGS -std=c99 -Wall -Wextra -pedantic -Isrc -o "$dec" src/trcdec.c src/vm1.c $codec $LDFLAGS ||
     ! $CC $CFLAGS -std=c99 -Wall -Wextra -pedantic -Isrc -o "$raw" tests/trcraw.c $codec $LDFLAGS; then
    echo "portable: build failed" >&2; exit 2
  fi
fi
if [ -n "${BUILD_ONLY:-}" ]; then echo "portable: built only"; exit 0; fi

if command -v md5sum >/dev/null 2>&1; then md5() { md5sum | cut -c1-32; }
elif command -v md5 >/dev/null 2>&1; then md5() { command md5 | tr -d ' \n' | tail -c 32; }
else echo "portable: neither md5sum nor md5 found" >&2; exit 2; fi

[ -r "$EXPECTED" ] || { echo "portable: cannot read $EXPECTED" >&2; exit 2; }

ok=0; failed=0
check() { # name got want
  if [ -n "$3" ] && [ "$2" = "$3" ]; then ok=$((ok + 1))
  else failed=$((failed + 1)); echo "FAIL $1: got '$2', want '$3'"; fi
}
want() { sed -n "s/^\([0-9a-f]*\)  $1\$/\1/p" "$EXPECTED"; }

for v in t2 t0 t1 t3mix mix oor-defined enc-low enc-mid enc-high fixed24; do
  m=; [ $v = fixed24 ] && m=--fixed24
  rm -f "$OUT/v.pcm"
  # shellcheck disable=SC2086
  $RUN "$raw" $m $V/$v.bin "$OUT/v.pcm" 2>/dev/null
  check $v "$(md5 < "$OUT/v.pcm")" "$(want $v)"
done

rm -f "$OUT/s.wav" "$OUT/s2.wav"
$RUN "$dec" $V/speech.vm1 "$OUT/s.wav" 2>/dev/null
check speech "$(tail -c +45 "$OUT/s.wav" | md5)" "$(want speech)"
check wav-header "$(dd if="$OUT/s.wav" bs=44 count=1 2>/dev/null | md5)" af5989706309e2e67e5695bd3dd2d26f
$RUN "$dec" $V/speech.vm1 "$OUT/s.wav" 2>/dev/null
check overwrite "$?:$(tail -c +45 "$OUT/s.wav" | md5)" "0:$(want speech)"
cp $V/speech.vm1 "$OUT/same.vm1"
# the same file under another spelling and through a hard link; the size limit stops a decoder that goes on
# to read what it writes
rm -f "$OUT/link.vm1"
ln "$OUT/same.vm1" "$OUT/link.vm1"
(ulimit -f 4096; $RUN "$dec" "$OUT/same.vm1" "$OUT/./same.vm1" 2>/dev/null)
check same-file "$?:$(md5 < "$OUT/same.vm1")" "1:$(md5 < $V/speech.vm1)"
(ulimit -f 4096; $RUN "$dec" "$OUT/same.vm1" "$OUT/link.vm1" 2>/dev/null)
check same-file-link "$?:$(md5 < "$OUT/same.vm1")" "1:$(md5 < $V/speech.vm1)"
$RUN "$dec" - - < $V/speech.vm1 > "$OUT/s2.wav" 2>/dev/null
check stdio "$(tail -c +45 "$OUT/s2.wav" | md5)" "$(want speech)"
check info "$($RUN "$dec" --info $V/speech.vm1 2>/dev/null | tr -d '\r')" \
  "$V/speech.vm1: TRC, 12000 Hz mono, 833 frames, 11.1 s"
for v in mono-low mono-mid stereo-low stereo-mid stereo-high; do
  rm -f "$OUT/m.wav"
  $RUN "$dec" $V/$v.vm1 "$OUT/m.wav" 2>/dev/null
  check $v "$(tail -c +45 "$OUT/m.wav" | md5)" "$(want $v)"
done
check wav-header-stereo "$(dd if="$OUT/m.wav" bs=44 count=1 2>/dev/null | md5)" a6f28469ae598fa12a7352bec6df8127

echo "portable: $ok ok, $failed failed"
[ $failed = 0 ]
