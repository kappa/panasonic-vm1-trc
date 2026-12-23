#!/bin/sh
# SPDX-License-Identifier: LGPL-2.1-or-later
# Make tests/vectors/mono-*.vm1 and stereo-*.vm1: the five TRC layouts known only from Panasonic's
# programs (docs/format.md, section 2). Synthetic speech (espeak-ng), a voice per channel, the right one
# after the left, so that a listener can tell which is which. Encoded by the original encoder the way those
# programs call it: silence detection off, input at a quarter of its level.
# Needs what tools/make-speech-vectors.sh needs; the files are committed for the same reason.
# Afterwards: tests/oracle-check.sh update-expected.
set -eu
cd "$(dirname "$0")/.."
V=tests/vectors; T=$(mktemp -d)
espeak-ng -v en-us -s 150 -w "$T/l.wav" "Left. One, two."
espeak-ng -v en-gb+f3 -s 150 -w "$T/r.wav" "Right. Three, four."
enc() { # CHANNEL RATE HZ NAME
  delay=0; [ "$1" = l ] || delay=2250
  ffmpeg -v error -y -i "$T/$1.wav" -af "aresample=$3,adelay=$delay,apad,volume=0.25" -t 4.5 \
    -fflags +bitexact -f s16le -ac 1 "$T/in.pcm"
  tools/oracle.sh --encode "$2" 0 "$T/in.pcm" "$T/$1-$4.bin"
}
for m in "0 8000 low" "1 8000 mid" "2 12000 high"; do
  # shellcheck disable=SC2086
  { enc l $m; enc r $m; }
  n=${m##* }
  [ $n = high ] || python3 tools/frames-to-vm1.py "$T/l-$n.bin" $V/mono-$n.vm1
  python3 tools/frames-to-vm1.py --right "$T/r-$n.bin" "$T/l-$n.bin" $V/stereo-$n.vm1
done
rm -r "$T"
