# Portability Test Matrix Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** `trcdec` builds and decodes bit-identically on every target in the matrix below, checked by one command per group of targets.

**Architecture:** One POSIX shell script, `tests/portable.sh`, builds `trcdec` and `trcraw` with a given compiler and compares their output with `tests/expected.md5`; it runs natively, through an emulator prefix, or build-only. Two drivers call it: `tools/portability/matrix.sh` for cross-compiled targets (compilers from containers and the Android NDK, binaries run on the host under qemu-user or Wine) and `tools/portability/bsd.sh` for the three BSDs in QEMU virtual machines. Whatever the matrix breaks is fixed in the sources, the failing target being the test.

**Tech Stack:** POSIX sh, C99, podman, qemu-user-static (binfmt already registered on the host), qemu-system-x86_64 with KVM, Wine, llvm-mingw, Android NDK 26.1, vmactions BSD images.

**Spec:** none separate. The requirements are Alex's request of 2026-12-16: compile and work on 32- and 64-bit Windows on x86 and ARM, on 32- and 64-bit ARM Android; compile on FreeBSD, OpenBSD and NetBSD; plus a big-endian target and RISC-V (emulated, and on his hardware). The same matrix is to be reused for the FFmpeg patch afterwards.

## The matrix

| Target | Compiler | Run |
|---|---|---|
| `linux-armv7` | `arm-linux-gnueabihf-gcc -static` (container) | `qemu-arm-static` |
| `linux-aarch64` | `aarch64-linux-gnu-gcc -static` (container) | `qemu-aarch64-static` |
| `linux-s390x` (big-endian) | `s390x-linux-gnu-gcc -static` (container) | `qemu-s390x-static` |
| `linux-riscv64` | `riscv64-linux-gnu-gcc -static` (container) | `qemu-riscv64-static` |
| `win-i686`, `win-x86_64` | llvm-mingw `*-w64-mingw32-clang` (container) | `wine` |
| `win-armv7`, `win-aarch64` | llvm-mingw (container) | build only |
| `android-armv7`, `android-aarch64` | NDK `armv7a-linux-androideabi21-clang`, `aarch64-linux-android21-clang`, `-static` | `qemu-arm-static`, `qemu-aarch64-static` |
| `freebsd`, `openbsd`, `netbsd` (amd64) | the system's `cc`, inside a VM | native |
| RISC-V hardware | the board's `cc` | native, run by Alex or over ssh |

## Global Constraints

- `tests/portable.sh` uses only POSIX sh, `cc`, and one of `md5sum` or `md5`; no bash, python, GNU-only options or `make`.
- Nothing under `/tmp` beyond a few MB: `/tmp` has a 6.3 GB per-user quota. VM images and container storage go under `${XDG_CACHE_HOME:-$HOME/.cache}/trcdec-port`.
- Third-party VM images and containers are untrusted: user-mode networking, no host directories mounted into a VM; a container gets only the repository, read-write, at `/src`.
- Panasonic's `trc.dll` and private recordings are not used by any of this; the reference is `tests/expected.md5`.
- No private paths in tracked files. Downloaded images are not committed.
- `make test` and `make lint` keep passing after every task (`TRC_DLL` exported for `make test` as before).
- Changes to files the web page is built from are followed by `make docs`.
- Commits are made only after the task's checks pass.

## Review Focus

Each of these has its test in the task named.

- Windows opens standard input and output in text mode: `trcdec - -` must still produce the same bytes as file-to-file (Task 1 check `stdio`, fixed in Task 3 if Wine shows it).
- A big-endian host: `trcraw` writes samples in host byte order today, and the WAV writer and container reader must not depend on it (Task 1 checks, fixed in Task 3).
- `char` is unsigned on ARM, s390x and RISC-V, and `long` is 32 bits on Windows: decode results must not change (the whole matrix, Tasks 2 and 3).
- A build directory whose path contains a space (Task 1, negative-test step).
- No `md5sum` and no `md5` on the target: the script must say so and exit 2, not report success (Task 1).

---

### Task 1: `tests/portable.sh`, and a `make` that works without GNU make

**Files:**
- Create: `tests/portable.sh`
- Create: `GNUmakefile` (the present `Makefile`, moved unchanged)
- Create: `Makefile` (POSIX subset: `build/trcdec` and `check`)
- Modify: `tests/trcraw.c` (write samples little-endian)
- Modify: `tests/run.sh` (two checks)
- Modify: `README.md` (one line), `AGENTS.md` (section "Portability")

**Interfaces:**
- Produces: `sh tests/portable.sh`, configured by environment only:
  - `CC` (default `cc`), `CFLAGS` (default `-O2`), `LDFLAGS` (default empty)
  - `RUN`: command prefix that runs a target binary (`wine`, `qemu-s390x-static`; default empty)
  - `EXE`: suffix of executables (`.exe`; default empty)
  - `OUT`: build and scratch directory (default `build/port/native`)
  - `BUILD_ONLY=1`: compile and link, run nothing
  - `EXPECTED`: checksum file (default `tests/expected.md5`)
  - exit 0 all checks passed, 1 a check failed, 2 cannot run (no compiler, no md5 tool); last line `portable: N ok, M failed` or `portable: built only`.
- Produces: `make` with any make builds `build/trcdec`; `make check` runs `sh tests/portable.sh`.

Checks the script makes after building `$OUT/trcdec$EXE` and `$OUT/trcraw$EXE` with `-std=c99 -Wall -Wextra -pedantic -Isrc`:

| Name | Command | Compared with |
|---|---|---|
| `t2 t0 t1 t3mix mix oor-defined enc-low enc-mid enc-high` | `trcraw V.bin OUT.pcm` | md5 of the output = line `V` of `$EXPECTED` |
| `fixed24` | `trcraw --fixed24 fixed24.bin OUT.pcm` | line `fixed24` |
| `speech` | `trcdec speech.vm1 OUT.wav`, bytes from 45 on | line `speech` |
| `wav-header` | first 44 bytes of that WAV | the 44 bytes a host build writes, kept in the script as an md5 |
| `stdio` | `trcdec - - < speech.vm1 > OUT2.wav`, bytes from 45 on | line `speech` |
| `info` | `trcdec --info speech.vm1` | `...: TRC, 12000 Hz mono, 833 frames, 11.1 s` |

- [ ] **Step 1: Failing tests.** Add to `tests/run.sh`: `check "portable: native build and checks" sh tests/portable.sh` and, when `bmake` is installed, `check "portable: builds with BSD make" sh -c 'rm -rf build/bm && mkdir build/bm && cp -r Makefile src build/bm/ && cd build/bm && bmake'`.
- [ ] **Step 2: See them fail.** Run `make test`. Expected: both new lines `FAIL` (no script; `bmake` stops at `ifneq`).
- [ ] **Step 3: Split the makefiles.** `git mv Makefile GNUmakefile`; write the new `Makefile` with only `CC ?= cc`, `CFLAGS ?= -O2`, the `build/trcdec` rule and `check`. No conditionals, no `$(shell)`.
- [ ] **Step 4: `trcraw` writes s16le** with the same two-byte loop `trcdec` uses, and its file comment says so.
- [ ] **Step 5: Write `tests/portable.sh`** to the interface above. md5: `md5sum` if present, else `md5`, both reading standard input.
- [ ] **Step 6: Tests pass.** `make test` prints `all tests passed`; `bmake -f Makefile` builds `build/trcdec`; `make lint` exits 0.
- [ ] **Step 7: The script can fail.** Each must hold:
  - a copy of `expected.md5` with one digit of `t2` changed, passed as `EXPECTED`: exit 1 and a line `FAIL t2`;
  - `PATH` reduced so neither md5 tool is found: exit 2;
  - `OUT="build/port/with space"`: exit 0;
  - `CC=false`: exit 2.
- [ ] **Step 8: Docs.** `README.md`, under "On the command line": plain `make` needs only a C99 compiler; the development targets need GNU make. `AGENTS.md`: section "Portability" naming the script, its variables and the two drivers.
- [ ] **Step 9: Commit** "Portable build and check script; plain Makefile for any make".

### Task 2: cross-compiled targets

**Files:**
- Create: `tools/portability/Containerfile` (Debian stable with `gcc-arm-linux-gnueabihf gcc-aarch64-linux-gnu gcc-s390x-linux-gnu gcc-riscv64-linux-gnu` and their libc development packages)
- Create: `tools/portability/matrix.sh`
- Modify: `.gitignore` if `build/port` is not already ignored through `build/`

**Interfaces:**
- Consumes: `tests/portable.sh` and its variables (Task 1).
- Produces: `tools/portability/matrix.sh [TARGET...]`: with no arguments runs the ten cross targets of the matrix; prints one line per target, `TARGET  ok|FAIL|built|skipped (reason)`, then the failing targets' output; exit 0 only if nothing failed. `skipped` is for a missing tool on the host (no NDK, no Wine, no podman) and does not fail the run.
- Environment: `ANDROID_NDK` (default: newest directory under `$HOME/Android/Sdk/ndk`), `LLVM_MINGW_IMAGE` (default `docker.io/mstorsjo/llvm-mingw:latest`), `CONTAINER` (default `podman`).

How each group works: the compile step runs `BUILD_ONLY=1 sh tests/portable.sh` inside the container (or on the host for the NDK) with `OUT=build/port/TARGET`; the check step runs `sh tests/portable.sh` again on the host with the same `OUT` and `RUN` set, where a second variable `PREBUILT=1` makes the script skip compiling and use the binaries already in `OUT`. Add `PREBUILT` to the script's interface in this task.

- [ ] **Step 1: Failing test.** `tools/portability/matrix.sh linux-s390x` does not exist: note the failure.
- [ ] **Step 2: Write the Containerfile and `matrix.sh`**, with `PREBUILT` added to `tests/portable.sh`.
- [ ] **Step 3: Run the matrix.** `tools/portability/matrix.sh`. Record the table. Targets that fail here are the input of Task 3; do not fix sources in this task.
- [ ] **Step 4: The driver can fail.** `CFLAGS=-DTRC_FRAME_SAMPLES=1 tools/portability/matrix.sh linux-aarch64` (or any define that breaks the build) reports `FAIL` and exits non-zero.
- [ ] **Step 5: `make test`, `make lint`; commit** "Cross-compiled portability matrix".

### Task 3: fix what the matrix found

**Files:** whichever of `src/trcdec.c`, `src/vm1.c`, `src/trc.c`, `tests/trcraw.c` the failures point at; `docs/index.html` if a web source changed.

One failure at a time, under superpowers:systematic-debugging: find the cause on the failing target, fix the source, rerun that target and then the whole matrix. Known candidates, to be confirmed by the matrix, not fixed on suspicion:

- `stdio` on `win-*`: standard input and output need binary mode (`_setmode(_fileno(f), _O_BINARY)` under `#ifdef _WIN32`).
- anything that reads or writes multi-byte values through memory on `linux-s390x`.
- warnings under `-Wall -Wextra -pedantic` from a compiler the project has not met (treated as failures only if they point at a real defect; list the others in the commit message).

- [ ] **Step 1:** for each failing target: reproduce, fix, rerun the target (expected `ok`).
- [ ] **Step 2:** `tools/portability/matrix.sh`: every line `ok`, `built` or `skipped`, none `FAIL`.
- [ ] **Step 3:** `make docs` if needed, `make test`, `make lint`, `make memcheck`.
- [ ] **Step 4: Commit** one commit per defect, the message naming the target that showed it.

If the matrix finds nothing, this task is a note in the ledger and no commit.

### Task 4: the BSDs

**Files:**
- Create: `tools/portability/bsd.sh`

**Interfaces:**
- Consumes: `tests/portable.sh` (Task 1).
- Produces: `tools/portability/bsd.sh freebsd|openbsd|netbsd`: fetches the newest amd64 image and its ssh key from the latest release of `github.com/vmactions/OS-builder` (asset names `OS-VERSION.qcow2.zst`, `OS-VERSION-host.id_rsa`; the newest is the highest version among assets without an architecture suffix) into the cache directory, boots it with `qemu-system-x86_64 -enable-kvm -snapshot`, user networking with ssh forwarded to a free local port, copies `src tests Makefile` in with `tar` over ssh, runs `make && sh tests/portable.sh` with the system's own `make` and `cc`, prints the output, powers the VM off. Exit status is that of the remote command; 2 if the VM did not come up within 5 minutes.
- The image is opened with `-snapshot`, so a run never changes it. Downloads are skipped when the file is already in the cache.

- [ ] **Step 1: Failing test.** `tools/portability/bsd.sh netbsd` does not exist (NetBSD first: its image is the smallest, about 350 MB).
- [ ] **Step 2: Write `bsd.sh`;** read the release's `.xml` asset once to learn the machine settings the image expects (disk bus, network card, firmware) and hard-code what is needed per OS.
- [ ] **Step 3: Run all three.** Expected last line each: `portable: 14 ok, 0 failed`. A failure goes back to Task 3's procedure.
- [ ] **Step 4: Commit** "BSD virtual machines for the portability check".

### Task 5: RISC-V hardware, and the record

**Files:**
- Modify: `AGENTS.md` (section "Portability": the results table with date and compiler versions)
- Modify: `README.md` (one line listing the platforms checked)

- [ ] **Step 1:** give Alex the three commands for the board: `git clone https://github.com/kappa/panasonic-vm1-trc && cd panasonic-vm1-trc && make check`. This needs the earlier tasks pushed, which is Alex's call; without a push, `scp` of `src tests Makefile` does the same. If he gives an ssh host, run it there.
- [ ] **Step 2:** write the results table into `AGENTS.md` and the one line into `README.md`; `make test`.
- [ ] **Step 3: Commit** "Record the platforms checked".

## Afterwards: FFmpeg

Not part of this plan. The same compilers and emulators are reused: FFmpeg's `configure` takes `--cross-prefix`, `--target-os`, `--arch` and `--target-exec` (the emulator prefix that `make fate` uses), so `matrix.sh`'s table of compiler and `RUN` per target carries over, with `make fate-dspg-trc fate-dspg-trc-seek` in place of `tests/portable.sh`.
