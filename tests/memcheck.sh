#!/bin/sh
# SPDX-License-Identifier: LGPL-2.1-or-later
# Run the decoder under Valgrind: every test vector, damaged input, and the command-line paths.
set -eu
cd "$(dirname "$0")/.."
V="valgrind -q --error-exitcode=9 --leak-check=full --errors-for-leak-kinds=all --track-origins=yes"
fail=0
run() { name=$1; want=$2; shift 2; rc=0; "$@" >/dev/null 2>build/memcheck.err || rc=$?
  if [ $rc = "$want" ]; then echo "ok   $name"; else echo "FAIL $name (exit $rc)"; cat build/memcheck.err; fail=1; fi; }
for v in tests/vectors/*.bin; do
  m=; [ "$(basename $v)" = fixed24.bin ] && m=--fixed24
  run "valgrind: $(basename $v)" 0 $V build/trcraw $m $v build/memcheck.pcm
done
[ -f build/damaged.bin ] && run "valgrind: damaged streams" 0 $V build/trcraw build/damaged.bin build/memcheck.pcm
head -c 1000000 /dev/urandom > build/memcheck.bin
run "valgrind: random bytes" 0 $V build/trcraw build/memcheck.bin build/memcheck.pcm
run "valgrind: trcdec" 0 $V build/trcdec tests/vectors/speech.vm1 build/memcheck.wav
run "valgrind: trcdec, stereo" 0 $V build/trcdec tests/vectors/stereo-low.vm1 build/memcheck.wav
run "valgrind: trcdec to stdout" 0 $V build/trcdec tests/vectors/speech.vm1 -
run "valgrind: trcdec --raw" 0 $V build/trcdec --raw -r 8000 tests/vectors/enc-low.bin build/memcheck.wav
run "valgrind: trcdec --info" 0 $V build/trcdec --info tests/vectors/speech.vm1 tests/vectors/speech.tkm
run "valgrind: trcdec, not a recording" 2 $V build/trcdec README.md build/memcheck.wav
run "valgrind: trcdec --info, not a recording" 2 $V build/trcdec --info README.md
run "valgrind: trcdec, same file" 1 $V build/trcdec tests/vectors/speech.vm1 tests/vectors/speech.vm1
run "valgrind: trcdec, no such file" 1 $V build/trcdec build/no-such-file build/memcheck.wav
[ $fail = 0 ] && echo "memcheck passed" || { echo "MEMCHECK FAILED"; exit 1; }
