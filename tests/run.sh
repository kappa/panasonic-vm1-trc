#!/bin/sh
# SPDX-License-Identifier: LGPL-2.1-or-later
# Test suite. Needs neither trc.dll nor Wine. Public samples come from tools/fetch-samples.sh.
set -eu
cd "$(dirname "$0")/.."
S=samples/public
fail=0
ok()   { echo "ok   $1"; }
bad()  { echo "FAIL $1"; fail=1; }
check() { name=$1; shift; if "$@" >/dev/null 2>&1; then ok "$name"; else bad "$name"; fi; }

if [ ! -f "$S/dictation-en.vm1" ]; then
  echo "SKIP: no samples; run tools/fetch-samples.sh"; exit 0
fi

# --- magic ---
m() { file -b -m magic/panasonic-sd-voice "$1"; }
magic_is() { [ "$(m "$1")" = "$2" ]; }
magic_not() { case "$(m "$1")" in Panasonic*) return 1;; esac; }
check "magic: TRC sample (en)"   magic_is "$S/dictation-en.vm1" "Panasonic SD Voice recording, TRC codec"
check "magic: TRC sample (long)" magic_is "$S/comm-ram-23.vm1"  "Panasonic SD Voice recording, TRC codec"
check "magic: mime type" [ "$(file -b --mime-type -m magic/panasonic-sd-voice "$S/dictation-en.vm1")" = "audio/x-panasonic-vm1" ]
check "magic: headerless VM1 not matched" magic_not "$S/dictation-jp-mo.vm1"
check "magic: unknown VM1 not matched"    magic_not "$S/unknown.vm1"
check "magic: text mentioning the name not matched" magic_not docs/superpowers/specs/2026-12-14-trc-open-decoder-design.md
check "magic: track index" magic_is "$S/dictation-en.tkm" "Panasonic SD Voice track index, first title \"Dictation_Sample\""
check "magic: playlist"    magic_is "$S/dictation-en.plm" "Panasonic SD Voice playlist"

[ $fail = 0 ] && echo "all tests passed" || { echo "TESTS FAILED"; exit 1; }
