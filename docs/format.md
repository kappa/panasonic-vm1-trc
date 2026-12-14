# Panasonic SD Voice (`.VM1`) and the TRC codec

A description of the files written by Panasonic IC recorders of roughly 2000–2008 and by the PC software
Voice Studio and Voice Editing. It was worked out from files and from the behaviour of Panasonic's decoder; nothing
here comes from Panasonic documentation except where the manual is named. What is not known is listed, not guessed.

Sample files: see `tools/fetch-samples.sh`.

## 1. Overview

A recorder or the PC software keeps recordings in this layout:

    SD_VOICE/
      SD_VC001/
        MOB001.VM1      one recording
        MOB002.VM1
        SD_VOICE.TKM    track index
        SD_VOICE.PLM    playlist
      SD_VC002/ ...

`.VM1` is a container. Three codecs are known to be carried in it, and they are not compatible with each other:

| Codec name in header | Used by (per Panasonic's manuals) |
|---|---|
| `TRC` | RR-US530/630 (mono); RR-US050/065/070/090/360/361/380/395/430/450/455/470/500/900 (some stereo) |
| `ADPCM2` | RR-XR320/330, RR-US520/620 |
| `G.726` | SD camcorders and "SD Voice" mobile devices |

TRC is the "Triple Rate CODER" of DSP Group (section 5). This document covers TRC as produced by RR-US530/630 in
HQ mode; that is the only variant for which files were available.

A `.pvc` file ("mail transfer format") is a ZIP archive holding one `SD_VOICE` tree, under a top folder `VEd1MAIL`.

## 2. `MOBnnn.VM1`

Numbers in the header are big-endian.

| Offset | Size | Content |
|---|---|---|
| 0x000 | 2 | `02 00` |
| 0x002 | 18 | ASCII `Panasonic SD Voice` |
| 0x01A | 8 | codec name, ASCII, zero-padded: `TRC` |
| 0x022 | 4 | mode word; `01 00 02 00` in every TRC HQ file seen |
| 0x032 | 2 | unknown; 0 in most files, `4A 38` in one |
| 0x072 | 2 | unknown; 0 in most files, `8C A0` in one |
| 0x200 | | audio data, to the end of the file |

All other header bytes are zero in every file seen.

**Audio data (TRC HQ).** A sequence of 512-byte blocks. Each block holds 21 frames of 24 bytes, followed by 8 bytes
of `FF`. The last block of a file is usually shorter: it ends after its last frame and has no padding.

One frame decodes to 160 samples of 16-bit mono audio at 12,000 Hz (13.33 ms), so the net bit rate is 14.4 kbit/s
and a block is 0.28 s.

**Headerless variant.** At least one Panasonic-made VM1 (not TRC; about 32 kbit/s, probably G.726) has the first
0x30 bytes zeroed: no signature and no codec name. Such files can only be recognised by their surroundings
(`SD_VOICE.TKM` next to them).

Not known: the meaning of the mode word and of the two unknown fields; the mode words, sample rates and block
layouts of the FQ and SP recording modes; stereo files; anything about the ADPCM2 and G.726 layouts (for ADPCM2
see github.com/vvant/vm1-decoder).

## 3. `SD_VOICE.TKM`

A sequence of 1,024-byte records, one per recording. Numbers are big-endian.

| Offset | Size | Content |
|---|---|---|
| 0x000 | 2 | ASCII `M4` |
| 0x002 | 2 | track number `nnn` of `MOBnnn.VM1` |
| 0x00A | 2 | `04 00` (the record size) |
| 0x00C | 4 | duration in milliseconds |
| 0x010 | 8 | differs between codecs; `00 0F 01 28 00 00 80 45` in TRC HQ files |
| 0x028 | 4 | `00 00 02 00` |
| 0x034 | 4 | `00 00 00 10` |
| 0x040 | 4 | size of the audio data in bytes (file size minus 0x200) |
| 0x100 | 1 | `01` |
| 0x101 | | title, zero-terminated; ASCII or Shift-JIS |

Recorders title a recording `TRC_HQ_dd/mm/yyyy hh:mm`: the recording time. PC software uses the name the user
gave. A second zero-terminated string may follow the title. The remaining fields are not understood.

## 4. `SD_VOICE.PLM`

Starts with `M1 00 00` and ASCII `SD-VOICE`. At 0x24 an `M2` record follows which repeats track number and
duration. Not examined further.

## 5. The TRC codec

To be written (frame types, bit allocation, decoding steps).

What is established from outside the decoder: a frame's first byte carries the frame type in its top two bits; HQ
recordings consist of type 2 frames only. Panasonic's decoder accepts frames of 11, 18, 24 and 4 bytes for types
0, 1, 2 and 3.
