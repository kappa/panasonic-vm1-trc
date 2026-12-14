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

Signatures: `file -m magic/panasonic-sd-voice MOB001.VM1`.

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

Eight are known, all in HQ mode:

- `samples.ffmpeg.org/A-codecs/pvc/`: `comm-ram-23.pvc`, `Dictation_sample.pvc`;
- Panasonic's support site: `Dictation_Sample_Pro.exe` (see `tools/fetch-samples.sh`);
- the Voice Editing Ver. 1 installer (`VE1.iso` in the Internet Archive item `PanasonicVoiceEditing2`):
  `Japanese_`, `English_` and `Chinese_Dictation_Sample.pvc` inside the InstallShield cabinet
  `Voice_Editing/data1.cab` (unpack with `unshield`). All three decode bit-identically to the original;
- `tests/vectors/speech.vm1` here: synthetic speech (espeak-ng) encoded with the original encoder, made for
  this project and under its licence.

The same installer holds the codec library as `trcL.dll` and `trcR.dll`: identical files, one per channel
of a stereo recording.

## Tests

    tools/fetch-samples.sh    # public sample recordings, about 2 MB
    make test

The suite needs neither Panasonic's software nor Wine: it compares against checksums of reference decodes. Those
were made with Panasonic's `trc.dll`, which is not part of this repository; `harness/README.md` describes how to
repeat that if you have the DLL. `tests/vectors/enc-*.bin` are the same synthetic speech at the three rates with
silence detection on (`tools/make-speech-vectors.sh`); the other vectors are generated field by field. The sanitizer part of the tests is built with clang (`make test SAN_CC=gcc` to
change that).

## Licence

LGPL-2.1-or-later. The numeric tables in `src/trc_tables.c` are the codec's constants, read from Panasonic's
decoder; a decoder cannot work without them.
