#!/bin/sh
# SPDX-License-Identifier: LGPL-2.1-or-later
# Reference decode with Panasonic's trc.dll:  oracle.sh [--fixed24] FRAMES.bin OUT.pcm
# FRAMES.bin is a bare frame stream; OUT.pcm gets 320 bytes of s16le per frame.
# Reference encode:  oracle.sh --encode RATE VAD IN.pcm FRAMES.bin   (RATE 0..2, VAD 0/1, s16le mono in)
# Needs TRC_DLL=/path/to/trc.dll (md5 a77bf340026ea6b919a4c8ff7ad0d937), wine, bwrap, clang, ld.
# The DLL is old untrusted code: it runs in a sandbox with no network and no view of /home or /mnt.
set -eu
here=$(cd "$(dirname "$0")/.." && pwd)
mode=
[ "${1:-}" = --fixed24 ] && { mode=fixed24; shift; }
[ "${1:-}" = --encode ] && [ $# = 5 ] && { mode="enc$2$3"; shift 3; }
[ $# = 2 ] || { echo "usage: oracle.sh [--fixed24] FRAMES.bin OUT.pcm | --encode RATE VAD IN.pcm FRAMES.bin" >&2; exit 1; }
[ -n "${TRC_DLL:-}" ] && [ -f "$TRC_DLL" ] || { echo "oracle: set TRC_DLL to the path of trc.dll" >&2; exit 1; }
[ "$(md5sum < "$TRC_DLL" | cut -d' ' -f1)" = a77bf340026ea6b919a4c8ff7ad0d937 ] || { echo "oracle: unexpected trc.dll (md5)" >&2; exit 1; }

R=${TRC_ORACLE_DIR:-$here/build/oracle}
mkdir -p "$R"
if [ ! -f "$R/h.exe" ] || [ "$here/harness/h.c" -nt "$R/h.exe" ]; then
  clang --target=i686-w64-windows-gnu -O1 -ffreestanding -fno-stack-protector -mno-stack-arg-probe \
    -c "$here/harness/h.c" -o "$R/h.o"
  ld -m i386pe -T "$here/harness/pe.x" -e _entry --subsystem console --enable-stdcall-fixup \
    -o "$R/h.exe" "$R/h.o" "${WINE_KERNEL32:-/usr/lib/wine-wow64/wine/i386-windows/kernel32.dll}"
fi
cp "$TRC_DLL" "$R/trc.dll"
cp "$1" "$R/in.bin"
rm -f "$R/out.pcm"
rc=0
bwrap --ro-bind / / --dev /dev --proc /proc --tmpfs /tmp --tmpfs /home --tmpfs /mnt --tmpfs /run \
  --bind "$R" /tmp/work --chdir /tmp/work --unshare-net --unshare-pid --unshare-ipc --die-with-parent \
  --setenv HOME /tmp/work --setenv WINEPREFIX /tmp/work/pfx --setenv WINEDEBUG -all \
  --unsetenv DISPLAY --unsetenv WAYLAND_DISPLAY \
  sh -c "wine h.exe $mode >/dev/null 2>&1; rc=\$?; wineserver -k 2>/dev/null; exit \$rc" || rc=$?
[ -f "$R/out.pcm" ] && cp "$R/out.pcm" "$2"
if [ $rc != 0 ]; then
  n=$(( $(stat -c %s "$R/out.pcm" 2>/dev/null || echo 0) / 320 ))
  echo "oracle: decoder failed (exit $rc) after $n frames" >&2
  exit 3
fi
