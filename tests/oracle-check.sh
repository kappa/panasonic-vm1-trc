#!/bin/sh
# SPDX-License-Identifier: LGPL-2.1-or-later
# Checks that need Panasonic's trc.dll (TRC_DLL=/path/to/trc.dll), Wine and bwrap.
# Not part of `make test`.
set -eu
cd "$(dirname "$0")/.."
S=samples/public
B=build/oracle-check
mkdir -p "$B"
fail=0
ok()  { echo "ok   $1"; }
bad() { echo "FAIL $1"; fail=1; }

oracle_pcm() { # name -> $B/name.pcm (reference decode of a public sample)
  python3 tools/vm1-to-frames.py "$S/$1.vm1" "$B/$1.bin"
  tools/oracle.sh --fixed24 "$B/$1.bin" "$B/$1.pcm"
}

mode_pcm() { # name -> $B/name.pcm (reference decode of tests/vectors/name.vm1, one library run per channel)
  case $1 in
  stereo-*)
    python3 tools/vm1-to-frames.py "tests/vectors/$1.vm1" "$B/$1.l.bin" "$B/$1.r.bin"
    tools/oracle.sh "$B/$1.l.bin" "$B/$1.l.pcm"
    tools/oracle.sh "$B/$1.r.bin" "$B/$1.r.pcm"
    python3 -c 'import sys
l, r = (open(n, "rb").read() for n in sys.argv[1:3])
assert len(l) == len(r)
out = bytearray(2 * len(l))
out[0::4], out[1::4], out[2::4], out[3::4] = l[0::2], l[1::2], r[0::2], r[1::2]
open(sys.argv[3], "wb").write(out)' "$B/$1.l.pcm" "$B/$1.r.pcm" "$B/$1.pcm" ;;
  *)
    python3 tools/vm1-to-frames.py "tests/vectors/$1.vm1" "$B/$1.bin"
    tools/oracle.sh "$B/$1.bin" "$B/$1.pcm" ;;
  esac
}

case "${1:-}" in
'')
  oracle_pcm dictation-en
  [ "$(stat -c %s "$B/dictation-en.pcm")" = $((381 * 320)) ] && ok "oracle: dictation-en is 381 frames" || bad "oracle: dictation-en length"
  oracle_pcm comm-ram-23
  n=$(stat -c %s "$B/comm-ram-23.pcm")
  [ "$n" -ge $((82374 * 240)) ] && [ "$n" -le $((82378 * 240)) ] && ok "oracle: comm-ram-23 is 823.76 s" || bad "oracle: comm-ram-23 length ($n bytes)"
  oracle_pcm dictation-jp-pro
  cp "$B/dictation-jp-pro.pcm" "$B/first.pcm"
  oracle_pcm dictation-jp-pro
  cmp -s "$B/first.pcm" "$B/dictation-jp-pro.pcm" && ok "oracle: deterministic" || bad "oracle: two runs differ"
  ;;
--private) # every *.VM1 under $TRC_PRIVATE_DIR: trcdec against the DLL. Prints counts and failing names only.
  [ -d "${TRC_PRIVATE_DIR:-}" ] || { echo "set TRC_PRIVATE_DIR"; exit 1; }
  same=0; differ=0; skipped=0
  find "$TRC_PRIVATE_DIR" -iname '*.vm1' | sort > "$B/list"
  while IFS= read -r f; do
    rc=0; build/trcdec "$f" "$B/p.wav" 2>/dev/null || rc=$?
    if [ $rc = 2 ]; then skipped=$((skipped + 1)); continue; fi
    python3 tools/vm1-to-frames.py "$f" "$B/p.bin"
    tools/oracle.sh --fixed24 "$B/p.bin" "$B/p.pcm" </dev/null
    if [ $rc = 0 ] && tail -c +45 "$B/p.wav" | cmp -s - "$B/p.pcm"; then same=$((same + 1))
    else differ=$((differ + 1)); echo "DIFFERS: $f"; fi
  done < "$B/list"
  rm -f "$B/list" "$B/p.wav" "$B/p.bin" "$B/p.pcm" build/oracle/in.bin build/oracle/out.pcm
  echo "private corpus: $same identical, $differ different, $skipped not TRC HQ"
  [ $differ = 0 ] || fail=1
  ;;
diff) # diff [--fixed24] FRAMES.bin: first frame and sample where build/trcraw and the DLL disagree
  shift
  m=; [ "$1" = --fixed24 ] && { m=--fixed24; shift; }
  tools/oracle.sh $m "$1" "$B/diff.ref"
  build/trcraw $m "$1" "$B/diff.out" 2>/dev/null
  if n=$(cmp "$B/diff.ref" "$B/diff.out" | sed 's/.*byte \([0-9]*\).*/\1/') && [ -z "$n" ]; then
    ok "diff: identical ($(( $(stat -c %s "$B/diff.ref") / 320 )) frames)"
  else
    bad "diff: first difference in frame $(( (n - 1) / 320 )), sample $(( (n - 1) % 320 / 2 ))"
  fi
  ;;
update-expected)
  {
    for s in dictation-en dictation-jp-pro comm-ram-23; do
      oracle_pcm $s
      echo "$(md5sum < "$B/$s.pcm" | cut -d' ' -f1)  $s"
    done
    for v in t2 t0 t1 t3mix mix fixed24 oor-defined enc-low enc-mid enc-high; do
      m=; [ $v = fixed24 ] && m=--fixed24
      tools/oracle.sh $m tests/vectors/$v.bin "$B/$v.pcm"
      echo "$(md5sum < "$B/$v.pcm" | cut -d' ' -f1)  $v"
    done
    for v in speech voice mono-low mono-mid stereo-low stereo-mid stereo-high; do
      mode_pcm $v
      echo "$(md5sum < "$B/$v.pcm" | cut -d' ' -f1)  $v"
    done
  } > tests/expected.md5
  cat tests/expected.md5
  ;;
esac
[ $fail = 0 ] || exit 1
