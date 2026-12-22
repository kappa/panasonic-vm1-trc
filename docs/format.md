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
| 0x022 | 1 | `01` |
| 0x024 | 1 | recording mode, see below; `02` in every TRC file seen |
| 0x032 | 2 | unknown; 0 in most files, `4A 38` in one |
| 0x072 | 2 | unknown; 0 in most files, `8C A0` in one |
| 0x200 | | audio data, to the end of the file |

All other header bytes are zero in every file seen.

**Audio data (TRC, mode 2).** A sequence of 512-byte blocks. Each block holds 21 frames of 24 bytes, followed by
8 bytes of `FF`. The last block of a file is usually shorter: it ends after its last frame and has no padding.

One frame decodes to 160 samples of 16-bit mono audio at 12,000 Hz (13.33 ms), so the net bit rate is 14.4 kbit/s
and a block is 0.28 s. The recorders call this mode HQ.

**The other TRC modes.** Voice Studio 2.30 and Voice Editing 2 write and read six layouts, chosen by the byte at
0x24. The codec name is `TRC` and the byte at 0x22 is 1 in all of them:

| 0x24 | Channels | Frame | Sample rate | Block |
|---|---|---|---|---|
| 0 | 1 | 11 bytes (type 0) | 8000 Hz | 528 bytes: 48 frames |
| 1 | 1 | 18 bytes (type 1) | 8000 Hz | 512 bytes: 28 frames + 8 bytes `FF` |
| 2 | 1 | 24 bytes (type 2) | 12000 Hz | 512 bytes: 21 frames + 8 bytes `FF` |
| 8 | 2 | 11 bytes | 8000 Hz | 528 bytes: 24 pairs of frames |
| 9 | 2 | 18 bytes | 8000 Hz | 512 bytes: 14 pairs + 8 bytes `FF` |
| 10 | 2 | 24 bytes | 12000 Hz | 512 bytes: 10 pairs + 32 bytes `FF` |

In a stereo file frames alternate: left, right, left, right. Each channel is a mono stream of its own, decoded
by its own copy of the library (`trcL.dll`, `trcR.dll`), and a block takes as many whole pairs as fit.

Only mode 2 has been seen in files. The other five rows are read from the code of the two programs, and files
laid out this way were generated for this project with the original encoder (`tests/vectors/mono-*.vm1` and
`stereo-*.vm1`); no recorder's or Panasonic program's file in these modes was available to compare with, and the
generated files were not opened in Panasonic's software. `trcdec` decodes these modes and says that they are
unconfirmed. Which of modes 0 and 1 the recorders call FQ and which SP is not known.

**How the programs find the padding.** They do not count frames. A frame whose first byte has its two top bits
set is taken as padding and not decoded; the reader skips 8 bytes there (22 in the low-rate modes). On every
mode 2 recording examined this gives the same frames as the fixed layout above, and all padding is `FF`. One
consequence: the two silence frame types of the codec (section 5.1), which begin with those bits, cannot be
stored in a VM1 file. Both programs also call the encoder with silence detection off.

**Headerless variant.** At least one Panasonic-made VM1 (not TRC; about 32 kbit/s, probably G.726) has the first
0x30 bytes zeroed: no signature and no codec name. Such files can only be recognised by their surroundings
(`SD_VOICE.TKM` next to them).

Not known: the meaning of the two unknown fields; anything about the ADPCM2 and G.726 layouts (for ADPCM2 see
github.com/vvant/vm1-decoder; the programs write 0, 1 or 2 at 0x24 for it as well).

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
| 0x051 | 7 | recording time in BCD: `yyyy mm dd hh mm ss`, e.g. `20 05 10 27 20 14 00` |
| 0x100 | 1 | `01` |
| 0x101 | | title, zero-terminated; ASCII or Shift-JIS |

Recorders title a recording `TRC_HQ_dd/mm/yyyy hh:mm`: the recording time. PC software uses the name the user
gave. A second zero-terminated string may follow the title. The remaining fields are not understood.

## 4. `SD_VOICE.PLM`

Starts with `M1 00 00` and ASCII `SD-VOICE`. At 0x24 an `M2` record follows which repeats track number and
duration. Not examined further.

## 5. The TRC codec

TRC is a CELP speech codec of the ITU-T G.723.1 family: tenth-order linear prediction transmitted as line spectral
pairs (LSP), an adaptive codebook for the pitch, a multipulse fixed codebook, a pitch postfilter and a formant
postfilter, plus silence frames with comfort noise. It is not G.723.1 and not TrueSpeech 8.5: the frame is 160
samples instead of 240, subframes are 40 or 80 samples, the pitch predictor has three taps instead of five, the LSP
codebooks have 7-bit indices, and none of the codebooks coincide. This section uses G.723.1 terms where the
structure is the same.

Everything below was verified by comparing a decoder written from this description (`src/trc.c`) with Panasonic's
`trc.dll`, sample for sample: on the public recordings, on speech encoded at each of the three rates by the
encoder in the same DLL (with and without silence detection), and on generated streams covering every frame
type and field value (see `tests/`). `src/trc.c` is the exact statement of the arithmetic; this text explains it.

### 5.1 Frames

A frame decodes to 160 samples of 16-bit mono PCM. Bits are read most significant bit first. The first bits give
the frame type:

| Type | First bits | Bytes | Content | Subframes |
|---|---|---|---|---|
| 0 | `00` | 11 | speech, low rate | 2 × 80 samples |
| 1 | `01` | 18 | speech, medium rate | 4 × 40 |
| 2 | `10` | 24 | speech, high rate | 4 × 40 |
| 3 | `110` | 4 | silence descriptor | 4 × 40 |
| 4 | `111` | 2 | nothing transmitted | 4 × 40 |

Panasonic's encoder takes the rate (0, 1, 2) and a silence-detection switch as arguments for every frame.
Voice Studio 2.30 and Voice Editing 2 use one rate for a whole file, with the sample rate that goes with it:

| Frame type | Sample rate | Bit rate per channel |
|---|---|---|
| 0 | 8000 Hz | 4.4 kbit/s |
| 1 | 8000 Hz | 7.2 kbit/s |
| 2 | 12000 Hz | 14.4 kbit/s |

Only type 2 has been seen in files (HQ recordings of RR-US530/630: every one of 2.6 million frames examined is
of type 2). The sample rates of the other two are read from the programs' code. Types 3 and 4 exist in the codec
only: a VM1 file cannot hold them (section 2).

### 5.2 Bit allocation

Fields in transmission order, widths in bits.

Type 2 (192 bits):

| Field | Bits | Meaning |
|---|---|---|
| type | 2 | `10` |
| LSP0, LSP1, LSP2 | 7 + 7 + 7 | LSP codebook indices |
| L0 | 7 | lag of subframe 0, minus 18 |
| D1 | 2 | lag of subframe 1, relative |
| D2 | 4 | lag of subframe 2, relative to subframe 0 |
| D3 | 2 | lag of subframe 3, relative |
| G, A (× 4 subframes) | 5 + 4 | adaptive codebook gain index; pulse amplitude index |
| S, S3 (× 4) | 4 + 3 | signs of the four and of the three pulses |
| P, P3 (× 4) | 10 + 7 | low bits of the two pulse position indices |
| X (× 2) | 11 | high parts of the position indices of two subframes, combined |

Type 1 (144 bits): type `01`; LSP0–2 (7 each); L0 (7), D1 (2), D2 (4), D3 (2); G, A (5 + 4) × 4; grid (1) × 4;
S (4) × 4; P (10) × 4; X (5) × 2.

Type 0 (88 bits): type `00`; LSP0–2 (7 each); L0 (7); C (12); G, A (5 + 4) × 2; grid (2) × 2; S (4) × 2;
P (8) × 2.

Type 3 (32 bits): `110`; LSP0–2 (7 each); gain index (5); 3 unused bits.

Type 4 (16 bits): `111`; 13 unused bits.

Derived values (div and mod on non-negative integers):

- Lags. `lag0 = L0 + 18`. With `base(l) = 140 if l ≥ 141, else max(l − 1, 18)`:
  `lag1 = base(lag0) + D1`, `lag2 = lag0 + 7 − D2`, `lag3 = base(lag2) + D3`.
  Type 0: `lag1 = lag0 + 5 − (C mod 209) mod 11`.
- Pulse positions, type 0: `pos0 = P0 + 256·(C div 209)`, `pos1 = P1 + 256·((C mod 209) div 11)`.
- Type 1, for the subframe pairs (0, 1) and (2, 3): `pos_a = P_a + 1024·(X div 5)`, `pos_b = P_b + 1024·(X mod 5)`.
- Type 2, same pairs: `pos3_a = P3_a + 128·(X div 225)`, `pos_a = P_a + 1024·((X mod 225) div 45)`,
  `pos3_b = P3_b + 128·((X mod 45) div 5)`, `pos_b = P_b + 1024·(X mod 5)`.

### 5.3 Valid ranges

| Value | Valid | Outside it |
|---|---|---|
| lag of any subframe | 18–143 | Below 18 (possible for subframe 2, and subframe 1 of type 0): decodes, well defined. Above 143: the original reads memory in front of its excitation history; this decoder uses 143 and reports the frame. |
| pos | 0–4844 | Fewer than four pulses are placed; well defined. |
| pos3 | 0–1139 | Fewer than three pulses; well defined. |
| X, C | any | Give out-of-range `pos`, `pos3` or lag as above. |
| silence gain index | 0–25 | The original reads past its gain table; this decoder uses 25 and reports the frame. |
| LSP indices | all values | Rare sequences of frames drive the lowest frequency below zero (step 1 of 5.5); the original then reads in front of its cosine table. This decoder uses 0 and reports the frame. |
| G, A, S, grid | all values | |

"Well defined" means the original produces a deterministic result from the frame and its state alone, and
this decoder produces the same (tested). The encoder was never seen to produce a value outside the valid column.

### 5.4 Decoder state

| State | Size | Initial value |
|---|---|---|
| previous LSP vector | 10 | the mean vector (`trc_lsp_mean`) |
| excitation history | 144 samples | 0 |
| synthesis filter memory | 10 samples | 0 |
| formant postfilter memory | 10 samples | 0 |
| postfilter gain | Q12 | 0x1000 |
| pulse amplitude index | | 0 |
| class of the previous frame | | speech |
| comfort noise: gain index, gain, random seed | | 0, `trc_fcb_gain[0]`, 0 |

Every frame depends on the state left by the frames before it, so after a damaged frame the output differs from
the original for some time even if all later frames are intact.

The same holds for a decoder started in the middle of a recording, as after a seek. Measured on the two recordings
in `tests/vectors`, starting at every second frame and comparing with a decode from the beginning: the output
becomes identical after 22 to 24 frames on median, but can take up to 146; the largest difference is below 0.5% of
full scale after 30 frames (0.4 s). A player that seeks should decode about that much ahead of the target and
discard it.

### 5.5 Decoding a frame

1. **LSP.** Types 0–3: the vector is the concatenation of `trc_lsp_cb0[LSP0]` (3 values), `trc_lsp_cb1[LSP1]`
   (3) and `trc_lsp_cb2[LSP2]` (4), plus the mean, plus a prediction from the previous frame:
   `lsp[i] = cb[i] + mean[i] + round(pred[i]·(prev[i] − mean[i]) / 2^15)`. Frequencies are Q15 fractions of half
   the sample rate (0x8000 = π). They are then forced apart: up to four passes that clip `lsp[0] ≥ 0x180`,
   `lsp[9] ≤ 0x7a80` and move every neighbouring pair that is closer than 0x140 apart symmetrically; a pass that
   leaves all distances ≥ 0x120 ends the procedure. (Moving a pair apart can push `lsp[0]` below 0x180 again, even
   below zero; that is not checked.) If four passes do not achieve that, the previous frame's vector
   is used. Type 4: the previous frame's vector is used.
2. **Excitation**, speech frames. The buffer is the 144 samples of history followed by the 160 new ones.
   For each subframe (`len` = 80 or 40), in order:
   - *Adaptive codebook.* If `lag ≤ len`, the history is first continued periodically: `e[n] = e[n − lag]` for
     `0 ≤ n ≤ len − lag`. Then, for n from `len − 1` down to 0, in place:
     `e[n] = round((g0·e[n − lag − 1] + g1·e[n − lag] + g2·e[n − lag + 1]) / 2^14)` with
     `(g0, g1, g2) = trc_acb_gain[G]`.
   - *Pulse amplitude.* `idx = clamp(round(0.75·(prev − 7)) + 7, 7, 17) + A − 7`, clamped to 0–25, where `prev`
     is the index of the previous subframe (kept across frames). The amplitude is `trc_fcb_gain[idx]` (powers of √2).
   - *Pulses.* Four pulses of that amplitude on the positions `grid + k·step`, `0 ≤ k < 20`, with step 4 (type 0)
     or 2 (types 1 and 2; in type 2 `grid` is 0). Type 2 adds three pulses on the odd positions `1 + 2k`.
     Positions are coded as one combinatorial number: walk k upwards with `m` pulses left to place; if
     `pos < C(19 − k, m − 1)` a pulse goes to this position (negative if the next sign bit, most significant
     first, is set) and m decreases; otherwise that binomial coefficient is subtracted from `pos`. (`trc_comb` holds
     the coefficients.)
   - *Pitch sharpening.* If `lag < len`, the pulse vector c is filtered in place, n ascending from `lag − 1`:
     `c[n] += round((g0·c[n − lag − 1] + g1·c[n − lag] + g2·c[n − lag + 1]) / 2^15)`, terms with a negative index
     omitted. The gain vector is that of the adaptive codebook, here at half its strength.
   - The excitation is the saturated sum of both contributions.

   The last 144 samples of the buffer become the history for the next frame.
3. **Pitch postfilter**, speech frames. It works on four blocks of 40 samples whatever the frame type (type 0 uses
   each lag for two blocks). For each block it searches the lags `lag − 2 … lag + 2` (139–143 if `lag + 2` exceeds
   143) for the largest positive correlation with the excitation that far back and, if `40·i + hi + 40 < 160` for block i and the largest
   candidate lag `hi`, that far forward. A three-tap least-squares predictor is computed for each
   candidate and the direction with the larger prediction gain wins. If the predicted signal p and the block s
   satisfy `E(s)·E(p) < 2·(s·p)²`, the block is replaced by `g·(s + w·p)` with w = 0.75, 0.4, 0.125 for types 0, 1,
   2 and g restoring the energy of s. The modified excitation feeds the synthesis filter; the history keeps the
   unmodified one.
4. **Comfort noise**, types 3 and 4. A type 3 frame sets the gain index; if the previous frame was speech it also
   sets the noise gain to `trc_fcb_gain[index]` and the seed to 0x5ba0. Then, for each of four 40-sample blocks:
   `gain = round((7·gain + trc_fcb_gain[index]) / 8)`, and for each sample `seed = int16(seed)·521 + 259`,
   `e = round(round(0.75·int16(seed))·gain / 2^15)`. The excitation history is set to zero. There is no pitch
   postfilter.
5. **Synthesis.** For subframe i of N the LSP vector is interpolated, `prev + (i + 1)/N·(cur − prev)`, converted
   to cosines with a 129-point table (`trc_cos`) and linear interpolation, and expanded to the predictor
   coefficients a (Q13) as in G.723.1. Synthesis: `y[n] = e[n] + Σ a[k]·y[n − 1 − k]`, k = 0…9.
6. **Formant postfilter.** `A(z/γn) / A(z/γd)` with γd = 0.75 and γn = 0.5, 0.6, 0.65 for types 0, 1 and 2–4
   (`trc_pf_num`, `trc_pf_den`), followed by a first-order tilt compensation whose coefficient is the normalised
   first autocorrelation of the first 30 samples of the filter's impulse response (scaled by 17/16, negative
   values taken as 0), followed by gain control: the ratio of the subframe's input and output amplitudes is
   smoothed sample by sample, `gain = 0.9375·gain + ratio/16`, and applied. The result is the output.

The original finally multiplies every sample by a volume factor and clips. The factor is 1 unless set through
a separate function of the DLL, `vSet_volume(decode, encode)`, in units of 1/256; the same call sets a factor
applied to the encoder's input. Voice Studio and Voice Editing both call it with (0x400, 0x40) right after
loading the library: decoded audio times 4, audio to be encoded times 1/4. So the codec carries speech 12 dB
below the level Panasonic's software plays it at, and recordings decoded as described here peak at about a fifth
of full scale. `trcdec` gives this level of the codec itself, factor 1, which loses nothing: times 4 can clip.

### 5.6 Tables

The codec's constants are in `src/trc_tables.c`, produced from the DLL by `tools/extract_tables.py`:

| Table | Size | Content |
|---|---|---|
| `trc_cos` | 129 | cos(π·k/128), Q14 |
| `trc_lsp_mean`, `trc_lsp_pred` | 10, 10 | mean LSP vector; predictor coefficients (about 0.6), Q15 |
| `trc_lsp_cb0`, `cb1`, `cb2` | 128×3, 128×3, 128×4 | LSP codebooks |
| `trc_acb_gain` | 32×3 | adaptive codebook tap vectors, Q14 |
| `trc_fcb_gain` | 26 | pulse amplitudes, 2^(k/2) |
| `trc_comb` | 4×20 | binomial coefficients C(19 − k, 3 … 0) |
| `trc_pf_den`, `trc_pf_num` | 10, 3×10 | powers of 0.75; of 0.5, 0.6, 0.65 (negated), Q15 |
| `trc_ppf_weight` | 3 | 0.75, 0.4, 0.125, Q15 |

### 5.7 Not known

- Files in the two lower rates and stereo files of other recorder models: none were available. Their layouts
  (section 2) come from code reading only.
- Voice Editing 2 knows four more TRC variants with blocks of 2048 or 2112 bytes, behind a different file
  wrapper. They were not followed.
- The encoder. The DLL contains one (`vEncode(pcm, frame, rate, silence_detection)`, 160 samples in, one frame
  out); it was run to make test streams, not analysed.
