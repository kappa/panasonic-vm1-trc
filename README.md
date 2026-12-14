# trcdec: Panasonic SD Voice `.VM1` recordings with the TRC codec

Panasonic IC recorders of the early 2000s (RR-US530, RR-US630 and relatives) store speech in `.VM1` files with a
proprietary codec called TRC ("Triple Rate CODER"). Until now the only way to play them was Panasonic's Windows
software of that time. This project aims to make the format readable everywhere:

- `magic/panasonic-sd-voice`: signatures for the `file` command;
- `docs/format.md`: a description of the files;
- `trcdec`: an independent decoder (in progress).

Try the signatures: `file -m magic/panasonic-sd-voice MOB001.VM1`.

Tests: `tools/fetch-samples.sh` downloads the public sample files, `make test` runs the suite.

Licence: LGPL-2.1-or-later.
