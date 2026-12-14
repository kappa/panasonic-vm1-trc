#!/bin/sh
# SPDX-License-Identifier: LGPL-2.1-or-later
# Make tests/vectors/enc-*.bin and speech.vm1: synthetic speech (espeak-ng) encoded by the original
# encoder in trc.dll. Needs espeak-ng, ffmpeg and what tools/oracle.sh needs. The result depends on the
# espeak-ng version, so the files are committed. Afterwards: tests/oracle-check.sh update-expected.
set -eu
cd "$(dirname "$0")/.."
V=tests/vectors; T=$(mktemp -d)
espeak-ng -v en-us -s 150 -w "$T/a.wav" "This is a test of the triple rate coder. One, two, three, four, five."
espeak-ng -v en-gb+f3 -s 130 -w "$T/b.wav" "A second voice, after a pause."
pcm() { # RATE OUT: voice, silence, voice, silence
  ffmpeg -v error -y -i "$T/a.wav" -f lavfi -t 1.5 -i "anullsrc=r=$1:cl=mono" -i "$T/b.wav" \
    -f lavfi -t 0.5 -i "anullsrc=r=$1:cl=mono" -filter_complex \
    "[0]aresample=$1[a];[2]aresample=$1[b];[a][1][b][3]concat=n=4:v=0:a=1,volume=0.5" \
    -fflags +bitexact -f s16le -ac 1 "$2"
}
# rate 0 and 1 run at 8000 Hz, rate 2 at 12000 Hz; with silence detection on, to get every frame type
pcm 8000 "$T/8.pcm"; tools/oracle.sh --encode 0 1 "$T/8.pcm" $V/enc-low.bin
pcm 8000 "$T/8.pcm"; tools/oracle.sh --encode 1 1 "$T/8.pcm" $V/enc-mid.bin
pcm 12000 "$T/12.pcm"; tools/oracle.sh --encode 2 1 "$T/12.pcm" $V/enc-high.bin
# as a recorder writes it: rate 2, no silence detection, in the container
pcm 12000 "$T/12.pcm"; tools/oracle.sh --encode 2 0 "$T/12.pcm" "$T/hq.bin"
python3 tools/frames-to-vm1.py "$T/hq.bin" $V/speech.vm1 $V/speech.tkm
rm -r "$T"
