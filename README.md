# trcdec: Panasonic SD Voice `.VM1` recordings with the TRC codec

Panasonic IC recorders of the early 2000s (RR-US530, RR-US630 and relatives) store speech in `.VM1` files with a
proprietary codec called TRC ("Triple Rate CODER", by DSP Group). The only way to play them used to be Panasonic's
Windows software of that time. This project makes the format readable everywhere:

- `trcdec`: an independent decoder, C99, no dependencies. Its output is bit-identical to that of Panasonic's
  decoder (except for damaged frames on which the original reads outside its own tables);
- `docs/format.md`: a description of the files and of the codec;
- `magic/panasonic-sd-voice`: signatures for the `file` command.

## Use

    make
    build/trcdec MOB001.VM1 MOB001.wav
    build/trcdec - - < MOB001.VM1 | ffplay -

The result is 16-bit mono WAV at 12 kHz. Recordings sit on the recorder or card as
`SD_VOICE/SD_VCnnn/MOBnnn.VM1`. A `.pvc` file ("mail transfer format" of Voice Studio / Voice Editing) is a ZIP
archive of such a tree: `unzip file.pvc` or `7z x file.pvc`.

`build/trcdec --info SD_VOICE.TKM MOB*.VM1` lists what the recorder's index knows about each recording (number,
recording time, length, title) and the codec and length of each file.

Signatures: `file -m magic/panasonic-sd-voice MOB001.VM1`.

## Without installing anything

`docs/index.html` is one self-contained page of about 40 KB with the decoder inside as WebAssembly. Open it in a browser, drop `.VM1` files on it, play them or save them as WAV. The files never
leave the computer, and the page works offline, from a web server or from disk. Its output is byte for byte
that of `trcdec`.

The page is built by `make web` (into `build/web/`; needs clang with the wasm32 target and `wasm-ld`, package
`lld`) and copied to `docs/` by `make docs`. It shows a source id at the bottom: a hash of the files it was built
from, printed by `tools/build-web.py --source-id`. `make test` fails if the committed page is behind the sources.

## What is supported

| | |
|---|---|
| TRC, HQ mode (RR-US530/630) | yes, verified against the original decoder |
| TRC, the two lower rates (FQ/SP modes) | the codec is implemented and verified on speech encoded with the original encoder, but no recorder file was available, so their container layout is unconfirmed and `trcdec` refuses them. `trcdec --raw -r 8000` decodes bare frames. |
| TRC stereo (other recorder models) | no; no files |
| `ADPCM2` (RR-XR320/330, RR-US520/620) | no; see github.com/vvant/vm1-decoder |
| `G.726` (SD camcorders, mobile devices) | no |

**Samples wanted.** If you have `.VM1` files recorded in FQ or SP mode, in stereo, or by another recorder model,
a short one would let the missing cases be added.

## Public recordings

Thirteen recordings by Panasonic recorders are known to be public, all in HQ mode. `trcdec` decodes every one
of them bit-identically to the original decoder.

- `samples.ffmpeg.org/A-codecs/pvc/`: `comm-ram-23.pvc`, `Dictation_sample.pvc`;
- Panasonic's support site: `Dictation_Sample_Pro.exe` (see `tools/fetch-samples.sh`);
- the Voice Editing Ver. 1 installer (`VE1.iso` in the Internet Archive item `PanasonicVoiceEditing2`):
  `Japanese_`, `English_` and `Chinese_Dictation_Sample.pvc` inside the InstallShield cabinet
  `Voice_Editing/data1.cab` (unpack with `unshield`);
- `SD_VC027.rar` (md5 `52f8096f95265148de7c46c36a2a39c3`), attached to a thread on the Polish forum
  elektroda.pl (`files.elektroda.pl/785725,sd_vc027.html`): seven recordings of 7 to 47 minutes by a forum
  member, 3.5 hours in total.

`tests/vectors/speech.vm1` is not a recording: it is synthetic speech (espeak-ng) encoded with the original
encoder, made for this project and under its licence.

The Voice Editing installer also holds the codec library as `trcL.dll` and `trcR.dll`: files identical to the
`trc.dll` of Voice Studio, one per channel of a stereo recording.

## Tests

    tools/fetch-samples.sh    # public sample recordings, about 2 MB
    make test

The suite needs neither Panasonic's software nor Wine: it compares against checksums of reference decodes. Those
were made with Panasonic's `trc.dll`, which is not part of this repository; `harness/README.md` describes how to
repeat that if you have the DLL. `tests/vectors/enc-*.bin` are the same synthetic speech at the three rates with
silence detection on (`tools/make-speech-vectors.sh`); the other vectors are generated field by field. The sanitizer part of the tests is built with clang (`make test SAN_CC=gcc` to
change that).

    make lint        # cppcheck and clang-tidy; the checks left out are explained in .clang-tidy
    make memcheck    # the decoder under Valgrind: all vectors, damaged and random input, the command line

## Where the facts come from

- The container: from the files themselves, and Panasonic's FAQ for the directory layout.
- The codec: from Panasonic's decoder library `trc.dll` (Voice Studio 2 for the RR-US360; also on the Voice
  Editing Ver. 1 disc). It was disassembled to write `docs/format.md` and run, in a sandbox, as the reference
  for every test. It is not redistributed here.
- Which recorder uses which codec: MultimediaWiki, "Panasonic SD Voice". That wiki lists the "Triple Rate
  Coder" among its undiscovered codecs; `docs/format.md` is the description it lacks.
- What the name stands for and the 8 kHz rates: strings and code in `Voice Studio.exe`.

What is still not known is listed at the end of `docs/format.md`.

## Credits

Claude, by Anthropic, did the reverse engineering and wrote the decoder in 2026, directed and checked by
Alex Kapranoff, whose recordings of 2004-2005 were the reason. Thanks to the people who kept Panasonic's
discs on the Internet Archive and the samples in the MPlayer and FFmpeg archives.

## Licence

LGPL-2.1-or-later. The numeric tables in `src/trc_tables.c` are the codec's constants, read from Panasonic's
decoder; a decoder cannot work without them.
