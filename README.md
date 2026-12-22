# trcdec: play Panasonic SD Voice `.VM1` recordings

Panasonic IC recorders of the early 2000s (RR-US530, RR-US630 and relatives) store speech in `.VM1` files with a
proprietary codec called TRC ("Triple Rate CODER", by DSP Group). The only way to play them used to be Panasonic's
Windows software of that time. This project is an independent, open decoder and a description of the format
(`docs/format.md`). Its output is bit-identical to that of Panasonic's decoder.

## In a browser

Open https://kappa.github.io/panasonic-vm1-trc/, drop `.VM1` files on it, play them or save them as WAV. The
files never leave the computer. The page is one self-contained file, `docs/index.html`, and also works offline.

## On the command line

    make
    build/trcdec MOB001.VM1 MOB001.wav
    build/trcdec --info SD_VOICE.TKM MOB*.VM1    # recording times, lengths, titles

The result is 16-bit WAV, mono at 12 kHz for the recorders this was made for. It is quiet, since that is the level the codec carries: Panasonic's
software plays it four times louder (`docs/format.md`, section 5.5). C99, no dependencies; any `make` builds it.
Tested on Linux, Windows, Android and the BSDs, mostly under emulation; `AGENTS.md` lists what exactly.

Recordings sit on the recorder or card as `SD_VOICE/SD_VCnnn/MOBnnn.VM1`. A `.pvc` file is a ZIP archive of such
a tree: `unzip file.pvc`.

## What is supported

| | |
|---|---|
| TRC, HQ mode (RR-US530/630) | yes |
| TRC, FQ and SP modes | experimental: decoded as Panasonic's programs would read them; no recorder's file was available to confirm it |
| TRC stereo (other recorder models) | experimental, for the same reason |
| `ADPCM2` (RR-XR320/330, RR-US520/620) | no; see github.com/vvant/vm1-decoder |
| `G.726` (SD camcorders, mobile devices) | no; FFmpeg decodes G.726 |

**Samples wanted.** If you have `.VM1` files recorded in FQ or SP mode, in stereo, or by another recorder model:
`trcdec` and the page decode the first three with a note that the result is unconfirmed. Whether it sounds right
is worth an issue either way, and a short file attached to it (zipped) would settle the matter.

## Public recordings

Nineteen recordings by Panasonic recorders were found on the public web, all in HQ mode. `trcdec` decodes every
one of them bit-identically to the original decoder.

- `samples.ffmpeg.org/A-codecs/pvc/`: `comm-ram-23.pvc`, `Dictation_sample.pvc`;
- Panasonic's support site: `Dictation_Sample_Pro.exe` (see `tools/fetch-samples.sh`);
- the Voice Editing Ver. 1 disc (`VE1.iso`, Internet Archive item `PanasonicVoiceEditing2`): three
  `*_Dictation_Sample.pvc` inside `Voice_Editing/data1.cab`;
- the Voice Editing Ver. 2 disc (`VoiceEditingV2.iso`, Internet Archive item `voice-editing-v-2`): the same
  three files, of which `Japanese_Dictation_Sample.pvc` is a different recording;
- the Voice Editing Ver. 2 update (`VEd2_Update.exe` in the item `PanasonicVoiceEditing2`; unpack with 7z, do
  not run): seven `*_Dictation_SampleV.pvc`, of which the French, German, Spanish and two Chinese are new;
- `files.elektroda.pl/785725,sd_vc027.html`: `SD_VC027.rar`, seven recordings, 3.5 hours.

## Development

    tools/fetch-samples.sh    # public sample recordings, about 2 MB
    make test

The tests need neither Panasonic's software nor Wine. See `AGENTS.md` for the rest.

## Credits

Claude, by Anthropic, did the reverse engineering and wrote the decoder in 2026, directed and checked by
Alex Kapranoff, whose recordings of 2004-2005 were the reason. Thanks to the people who kept Panasonic's
discs on the Internet Archive and the samples in the MPlayer and FFmpeg archives.

## Licence

LGPL-2.1-or-later. The numeric tables in `src/trc_tables.c` are the codec's constants, read from Panasonic's
decoder; a decoder cannot work without them.
