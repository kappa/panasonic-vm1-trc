# Notes for agents

## After changing anything the web page is built from

`docs/index.html` is a committed build product. It carries a source id (page footer and `<meta name="source">`):
a hash of the files it was built from, `WEB_DEPS` in the `Makefile`. `make test` fails if the
committed page is behind them.

    make docs                          # rebuild and copy to docs/index.html
    make source-id                     # id of the current sources

## `file` signatures

`magic/panasonic-sd-voice` holds signatures for the `file` command, covered by `make test`:

    file -m magic/panasonic-sd-voice MOB001.VM1

## Where bit-exactness stops

`trcdec` matches the original decoder except on damaged frames whose fields fall outside the valid ranges: there
the original reads outside its own tables (`docs/format.md`, table of valid values).

## The original library

`trcL.dll` and `trcR.dll` in the Voice Editing installer are identical to the `trc.dll` of Voice Studio, one per
channel of a stereo recording. None of them is in this repository; `tools/oracle.sh` runs a copy given in
`TRC_DLL`, sandboxed.

## Building and checking

    make                # build/trcdec
    make web            # build/web/index.html; needs clang with the wasm32 target and wasm-ld (package lld)
    make test           # sanitizer part is built with clang; make test SAN_CC=gcc changes that
    make lint           # cppcheck and clang-tidy; the checks left out are explained in .clang-tidy
    make memcheck       # the decoder under Valgrind: all vectors, damaged and random input, the command line

`build/trcdec - -` reads standard input and writes standard output. `build/trcdec --raw -r 8000` decodes bare
frames. In a `.VM1`, the two lower rates and stereo are decoded with a request to report the result: their
layouts are known from Panasonic's programs (`docs/format.md`, section 2) but not confirmed with a recorder's
file. `confirmed` in `src/vm1.c` is the switch to change when one turns up.

## Portability

`Makefile` works with GNU make and the BSD makes. `tests/portable.sh` builds `trcdec` and `trcraw` with `$CC` and compares their decodes with
`tests/expected.md5`, using only sh, a compiler and `md5sum` or `md5`; `make check` runs it. Its variables (`CC`,
`CFLAGS`, `LDFLAGS`, `RUN`, `EXE`, `OUT`, `BUILD_ONLY`, `PREBUILT`, `EXPECTED`) are described at its top.

    tools/portability/matrix.sh [TARGET...]            # cross-compiled; runs under qemu-user or Wine
    tools/portability/bsd.sh freebsd|openbsd|netbsd    # inside a virtual machine, with its own make and cc

`matrix.sh` takes its compilers from a container it builds (`tools/portability/Containerfile`), from the
llvm-mingw image and from the Android NDK, and skips targets whose tools are missing. The containers build
without network and can write only `build/port`, but what they build then runs on the host, unconfined. `bsd.sh` fetches images of
the vmactions project and runs them without access to the host or the network. Images, containers' output and the Wine prefix stay out of the repository, under
`~/.cache/trcdec-port` (about 10 GB with all three BSDs) and `build/port`.

Checked on 2026-12-16, all checks of `tests/portable.sh` passing where run (17 then; with the 6 added for the
lower rates and stereo, the Linux and Windows rows were run again on 2026-12-22):

| Target | Compiler | Run |
|---|---|---|
| Linux armv7, aarch64, s390x (big-endian), riscv64 | Debian 13 cross gcc 14.2.0, static | qemu-user |
| Windows i686, x86_64 | llvm-mingw clang 23.1.8 | Wine 11.23, not real Windows |
| Windows armv7, aarch64 | llvm-mingw clang 23.1.8 | built, not run |
| Android armv7, aarch64 (API 29, static) | NDK r26b clang | qemu-user |
| FreeBSD 15.0-BETA5, OpenBSD 7.8 (clang 19.1.7), NetBSD 10.1 (gcc 10.5.0), amd64 | the system's | native, in QEMU |

Static Android programs for API levels below 29 abort at start, and 32-bit Bionic refuses process ids above
65535, which is why that target runs in a process id namespace of its own.

## Test data

The tests compare against checksums of reference decodes (`tests/expected.md5`) made with Panasonic's `trc.dll`;
`harness/README.md` describes how to repeat that. `tests/vectors/speech.vm1` and `enc-*.bin` are synthetic
speech (espeak-ng) encoded with the original encoder at the three rates (`tools/make-speech-vectors.sh`), made
for this project and under its licence; `mono-*.vm1` and `stereo-*.vm1` are the same kind of speech in the
layouts known only from Panasonic's programs (`tools/make-mode-vectors.sh`). The other vectors are generated
field by field.
`tests/vectors/voice.vm1` is a real recording, the author's own voice on one of these recorders in the 2000s,
also under the project's licence.

## Unpacking the public recordings

- `SD_VC027.rar` has md5 `52f8096f95265148de7c46c36a2a39c3`; 7z cannot open it, `bsdtar -xf` can.
- `data1.cab` on `VE1.iso` is an InstallShield cabinet: unpack with `unshield`.
- Recordings without a stated licence are referenced by URL, not committed (`samples/` is git-ignored).

## Where the facts come from

- The container: from the files themselves, and Panasonic's FAQ for the directory layout.
- The codec: from `trc.dll` (Voice Studio 2 for the RR-US360), disassembled to write `docs/format.md` and run as
  the reference for every test.
- Which recorder uses which codec: MultimediaWiki, "Panasonic SD Voice", which lists the "Triple Rate Coder"
  among its undiscovered codecs.
- What the name stands for, the 8 kHz rates, the header's mode byte, the stereo and lower-rate layouts and the
  playback volume: strings and code in `Voice Studio.exe` (2.30) and `Voice Editing.exe` (Ver. 2), read, not run.
