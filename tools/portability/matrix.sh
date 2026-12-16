#!/bin/sh
# SPDX-License-Identifier: LGPL-2.1-or-later
# Build trcdec for other platforms and run tests/portable.sh on the results:  matrix.sh [TARGET...]
# Compilers come from two containers and the Android NDK; the programs run here under qemu-user or Wine.
#   CONTAINER         podman or docker                         (podman)
#   LLVM_MINGW_IMAGE  image with the Windows compilers         (docker.io/mstorsjo/llvm-mingw:latest)
#   ANDROID_NDK       NDK directory                            (newest under $HOME/Android/Sdk/ndk)
# A target whose tools are missing is skipped. Exit 0 unless a target failed.
set -u
cd "$(dirname "$0")/../.." || exit 2
# shellcheck disable=SC3045
ulimit -c 0   # an emulator that aborts would leave a core dump here, with the environment in it
: "${CONTAINER:=podman}" "${LLVM_MINGW_IMAGE:=docker.io/mstorsjo/llvm-mingw:latest}"
# shellcheck disable=SC2012
: "${ANDROID_NDK:=$(ls -d "$HOME"/Android/Sdk/ndk/* 2>/dev/null | sort -V | tail -n 1)}"
CACHE=${XDG_CACHE_HOME:-$HOME/.cache}/trcdec-port
IMAGE=localhost/trcdec-port
ALL="linux-armv7 linux-aarch64 linux-s390x linux-riscv64 win-i686 win-x86_64 win-armv7 win-aarch64
     android-armv7 android-aarch64"
# shellcheck disable=SC2086
[ $# -gt 0 ] || set -- $ALL
have() { command -v "$1" >/dev/null 2>&1; }

in_container() { # image cc out
  mkdir -p build/port
  "$CONTAINER" run --rm --network none --security-opt label=disable \
    -v "$PWD":/src:ro -v "$PWD/build/port":/src/build/port -w /src \
    -e CC="$2" -e OUT="$3" -e CFLAGS="${CFLAGS:--O2}" -e LDFLAGS="${LDFLAGS:-}" -e EXE="${EXE:-}" -e BUILD_ONLY=1 \
    -e PREBUILT= \
    "$1" sh tests/portable.sh
}

# sets how to build ($where: cross, mingw or ndk; $cc; $LDFLAGS; $EXE) and how to run ($run; empty: build only)
target() {
  LDFLAGS=-static; EXE=; run=; ns=
  case $1 in
    linux-armv7)     where=cross; cc=arm-linux-gnueabihf-gcc; run=qemu-arm-static;;
    linux-aarch64)   where=cross; cc=aarch64-linux-gnu-gcc;   run=qemu-aarch64-static;;
    linux-s390x)     where=cross; cc=s390x-linux-gnu-gcc;     run=qemu-s390x-static;;
    linux-riscv64)   where=cross; cc=riscv64-linux-gnu-gcc;   run=qemu-riscv64-static;;
    win-i686)        where=mingw; cc=i686-w64-mingw32-clang;    run=wine;;
    win-x86_64)      where=mingw; cc=x86_64-w64-mingw32-clang;  run=wine;;
    win-armv7)       where=mingw; cc=armv7-w64-mingw32-clang;;
    win-aarch64)     where=mingw; cc=aarch64-w64-mingw32-clang;;
    # API 29 is the first whose static programs start; 32-bit Bionic refuses process ids above 65535,
    # so that one runs in a process id namespace of its own
    android-armv7)   where=ndk; cc=armv7a-linux-androideabi29-clang; run=qemu-arm-static; ns=1;;
    android-aarch64) where=ndk; cc=aarch64-linux-android29-clang;    run=qemu-aarch64-static;;
    *) return 1;;
  esac
  case $where in mingw) EXE=.exe; LDFLAGS=;; esac
}

one() { # target; prints the status word, leaves the log in $log
  out=build/port/$1; log=$out.log; mkdir -p build/port
  target "$1" || { echo "unknown target" > "$log"; echo FAIL; return; }
  case $where in
    cross)
      have "$CONTAINER" || { echo "skipped (no $CONTAINER)"; return; }
      "$CONTAINER" image exists $IMAGE 2>/dev/null ||
        "$CONTAINER" build -q -t $IMAGE -f tools/portability/Containerfile tools/portability > "$log" 2>&1 ||
        { echo FAIL; return; }
      in_container $IMAGE "$cc" "$out" > "$log" 2>&1 || { echo FAIL; return; };;
    mingw)
      have "$CONTAINER" || { echo "skipped (no $CONTAINER)"; return; }
      in_container "$LLVM_MINGW_IMAGE" "$cc" "$out" > "$log" 2>&1 || { echo FAIL; return; };;
    ndk)
      bin=$ANDROID_NDK/toolchains/llvm/prebuilt/linux-x86_64/bin
      [ -x "$bin/$cc" ] || { echo "skipped (no Android NDK)"; return; }
      CC="$bin/$cc" OUT="$out" LDFLAGS="$LDFLAGS" BUILD_ONLY=1 PREBUILT='' sh tests/portable.sh > "$log" 2>&1 ||
        { echo FAIL; return; };;
  esac
  [ -n "$run" ] || { echo built; return; }
  have "$run" || { echo "built, not run (no $run)"; return; }
  [ -z "$ns" ] || run="unshare --user --map-root-user --pid --fork $run"
  if [ "$run" = wine ]; then
    # its own prefix, made without a display so that nothing asks to install Mono or Gecko
    mkdir -p "$CACHE"
    run="env -u DISPLAY -u WAYLAND_DISPLAY WINEDEBUG=-all WINEDLLOVERRIDES=mscoree,mshtml= WINEPREFIX=$CACHE/wine wine"
    [ -d "$CACHE/wine" ] || $run wineboot --init >> "$log" 2>&1
  fi
  if BUILD_ONLY='' PREBUILT=1 RUN="$run" EXE="$EXE" OUT="$out" sh tests/portable.sh >> "$log" 2>&1; then
    echo ok
  else
    echo FAIL
  fi
}

failed=
for t; do
  s=$(one "$t")
  printf '%-16s %s\n' "$t" "$s"
  case $s in FAIL) failed="$failed $t";; esac
done
for t in $failed; do echo; echo "== $t"; cat "build/port/$t.log"; done
[ -z "$failed" ]
