# Oracle harness

`h.c` is a small Win32 program that loads Panasonic's `trc.dll` (not included; it ships with Voice Studio 2) and
decodes a stream of TRC frames with it. It is the reference against which `trcdec` is tested.

`tools/oracle.sh --encode` runs the encoder of the same DLL instead (PCM in, frames out).

Use `tools/oracle.sh`, which builds it and runs it under Wine inside a `bwrap` sandbox. `pe.x` is a linker script,
needed because some distributions ship `ld` with the `i386pe` target but without its script. The program is
freestanding, so no MinGW runtime or 32-bit libc is required: clang, binutils and Wine's 32-bit `kernel32.dll`
are enough.
