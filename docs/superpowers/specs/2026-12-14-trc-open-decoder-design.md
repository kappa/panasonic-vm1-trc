# Open support for Panasonic SD Voice `.VM1` / TRC: design

Date: 2026-12-14. Background and all facts about the format: `SUMMARY.md`, `chatgpt_deep_research.md`.

## Intent

People who still hold recordings from Panasonic IC recorders (RR-US530/630 and relatives) cannot identify or play
them without Panasonic's Windows software of 2002–04. Make the format available to them: tools recognise the files,
and a decoder exists that contains no Panasonic code and runs anywhere.

## Goals

1. **Signature**: a `file(1)` magic entry for Panasonic SD Voice files, ready for upstream.
2. **Format description**: one document describing container and, as it becomes known, the TRC bitstream.
3. **Standalone open decoder**: `trcdec in.vm1 out.wav`, in C, producing output **bit-identical** to `trc.dll`.
4. Code shaped so that a later port to ffmpeg (libavcodec decoder + libavformat demuxer) is short.

## Non-goals (this project)

- The ffmpeg submission itself. It is the next project and gets its own design.
- An encoder.
- The other VM1 codecs: ADPCM2 (github.com/vvant/vm1-decoder exists) and G.726. `trcdec` names the codec it found
  and refuses politely.
- Stereo TRC of other models: no samples and no evidence that this DLL handles it.
- Reading `.pvc` directly (it is a ZIP; the README says `unzip` first).
- Playlist files (`.PLM`), GUI, packaging for distributions.

## Anti-goals

- Shipping any byte of Panasonic's software, or code translated line by line from its disassembly without
  understanding. The decoder is written from our own description of the algorithm.
- A decoder that "sounds right" but is not verified against the original.
- Private recordings or their decoded audio in the repository, in tests or in commit history.

## Constraints

- `trc.dll` (md5 `a77bf340026ea6b919a4c8ff7ad0d937`) stays outside the repository. It is used locally as the reference:
  the existing harness (`harness/`) runs it under Wine inside a `bwrap` sandbox without network.
- Alex's 172 recordings are private: usable locally for testing, never copied into the project.
- Public samples (`samples.ffmpeg.org/A-codecs/pvc/`) have no stated licence: tests fetch them by URL and check md5;
  they are not committed.
- Anything outward-facing (pushing a public repository, mailing the `file` maintainers, editing wikis) is done by
  Alex or after his explicit go-ahead, one action at a time.

## Approaches considered

1. **Reuse ffmpeg's TrueSpeech or G.723.1 decoder with a new demuxer.** Rejected after checking: TRC frames are
   24 bytes → 160 samples (TrueSpeech 32 → 240, G.723.1 24/20 → 240), and none of their codebooks occur in
   `trc.dll`. TRC is a relative, not the same codec.
2. **ffmpeg-native decoder from the start.** One piece of work, but nothing usable until upstream review ends, and
   testing inside the ffmpeg tree is slower.
3. **Standalone C decoder first, bit-exact against the DLL, shaped after `g723_1dec.c`; ffmpeg port afterwards.**
   **Chosen by Alex (2026-12-14).** Usable the day it works; the DLL gives an exact test; the port is mechanical.

## What is known going in

- Container: fully described in `SUMMARY.md` §3 (HQ mode).
- Codec: CELP family, 10 LPC coefficients, 160-sample frames, subframes 4 × 40 or 2 × 80. Frame length by type
  (top two bits of the first byte): 0 → 11, 1 → 18, 2 → 24, 3 → 4 bytes (silence descriptor), 4 → 2.
- The DLL's tables resemble G.723.1 in design (LSP codebooks split 3 + 3 + 4, similar mean LSP vector, multi-tap
  pitch-gain codebook, combinatorial pulse coding, 4-byte silence frame). This comes from reading tables, not from
  the decode path, and is a lead, not a fact.
- DLL landmarks: `vDecode(short *pcm160, const uint8_t *frame)`, bit unpacker 0x1000fa80, inner decode 0x10001080,
  decoder state 0x1001b210, tables in `.data` from file offset 0x19090.

## Public samples (searched 2026-12-14; local copies in `samples/public/`, not committed)

| File | Source | Content |
|---|---|---|
| `comm-ram-23.pvc` | samples.ffmpeg.org/A-codecs/pvc/ | TRC HQ, 823.76 s |
| `Dictation_sample.pvc` | same; identical (md5) to the file inside Panasonic's `Dictation_sample.exe` | TRC HQ, 5 s, English |
| `Dictation_Sample_Pro.exe` → `.pvc` | `https://eww.pavc.panasonic.co.jp/cnc/ve/support/Dictation_Sample_Pro.exe` (live; md5 `502e3373a5727086b7ccb93b663ab5e7`) | **new:** TRC HQ, 17.1 s, Japanese |
| `Dictation_Sample_Mo.exe` → `.pvc` | `https://eww.pavc.panasonic.co.jp/cnc/ve/support/Dictation_Sample_Mo.exe` (live; md5 `8b7eb436976475ca423e912d2e1aa8f7`) | not TRC: VM1 whose first 0x30 header bytes are zero, about 32 kbit/s, *probably* G.726 |
| `1162053294289920.VM1` | samples.ffmpeg.org | not TRC HQ (no block padding), no header; unidentified |

The `.exe` files are ZIP self-extractors; `7z x` unpacks them without running anything. None of Panasonic's three
files is in the Wayback Machine. Not found: any FQ/SP or stereo TRC file. Unchecked lead: the Voice Editing
installer CDs on the Internet Archive (`PanasonicVoiceEditing2`, `voice-editing-v-2`; 370–690 MB images) may
carry demo recordings.

Consequence for the signature: some VM1 files have no `Panasonic SD Voice` string at all. The magic entry cannot
recognise those; `docs/format.md` says so.

## Design

### Part A: signature and format description (small, first)

- `magic/panasonic-sd-voice`: a magic fragment. Match `02 00` at offset 0 and the string `Panasonic SD Voice` at
  offset 2; print the codec name from offset 0x1A (`TRC`, `ADPCM2`, `G.726`). Output like
  `Panasonic SD Voice recording, TRC codec`. Add a MIME type line (`audio/x-panasonic-vm1`, our invention).
- Tested with `file -m` on the two public samples (unzipped), on Alex's files locally, and on a few unrelated files
  for false positives. The third public sample (no Panasonic header) must stay "data".
- `.TKM`: add a signature only if a pattern stronger than the two bytes `M4` is found; otherwise leave it out.
- Before preparing the upstream submission, check that the current upstream magic database has no entry yet.
- `docs/format.md`: the container description from `SUMMARY.md` §3, cleaned of project history; grows a codec
  chapter during Part B. It is the source text for later wiki edits.

### Part B: decoder

**Method.** Two documents of ours stand between the DLL and the code:

1. Disassemble/decompile the decode path of `trc.dll` (`vInitDecoder`, `vDecode` and what they call).
2. Write the algorithm down in `docs/format.md` (bit allocation per frame type, tables, decoding steps), using
   G.723.1 vocabulary where the structure matches.
3. Implement `trcdec` from that description.
4. Compare against the DLL, frame by frame; fix description and code together.

**Code layout** (C99, no dependencies beyond libc):

- `src/trc.h`, `src/trc.c`: the codec. `trc_init(TRCContext *)`, `trc_frame_size(first_byte)`,
  `trc_decode_frame(TRCContext *, const uint8_t *frame, int16_t pcm[160])`. No I/O, no globals, fixed-point
  integer arithmetic only. This is the part that moves to libavcodec.
- `src/trc_tables.c`: codebooks and constants.
- `src/vm1.h`, `src/vm1.c`: container: header check, codec name, iteration over 512-byte blocks and frames. This
  is the part that becomes the demuxer.
- `src/trcdec.c`: command line and WAV writer. `trcdec in.vm1 out.wav`; `-` for stdout; non-TRC files and unknown
  header values are reported and refused, not guessed.
- `Makefile`; `tests/`.

**Tables.** The codebooks are numeric data taken from the DLL (no decoder can work without them; ffmpeg's
reverse-engineered codecs do the same). They are extracted by a script kept in `tools/`, so their origin is
reproducible.

**Verification.**

- The harness gains a mode that decodes an arbitrary frame stream and writes PCM per frame, so the DLL is an oracle
  for any input.
- *Real audio:* the two public samples, and all 172 private files locally. Pass = every sample identical.
- *Synthetic frames:* generated streams with valid frame types, including types 0, 1, 3 and mixed sequences.
  This exercises FQ/SP and silence frames although no such recordings exist, and reaches code paths real speech
  seldom takes. Pass = identical output, decoder state included (checked by continuing the stream).
- *Scope of "bit-identical"* (my call): it holds for every frame whose fields are within the ranges the format
  defines. Where a field value makes the DLL read outside its tables or crash, `trcdec` does not imitate it: the
  frame is decoded with the value clamped, `trc_decode_frame` returns an error code, and `trcdec` warns once. The
  decoder never reads outside its own tables. So the generator is field-aware (built once the bit allocation is
  known; plain random bits serve earlier as a smoke test), and `docs/format.md` states the valid ranges.
- What runs without the DLL (and so in public CI): the synthetic streams are generated from a fixed seed and
  committed as small files together with the md5 of the expected PCM; the public samples are fetched and checked
  the same way. What needs the DLL: regenerating those expectations, and the private corpus.
- The tests are few and check decoded output, not internals.

**Modes other than HQ.** The DLL decodes frame types 0 and 1, so the codec part will be verified for them. Unknown:
their sample rates, header mode words and block layout (frames per 512-byte block, padding). The manual hints at
8 kHz and 6.4 kHz. First look whether `vEncode` / `vInitEncoder` and Panasonic's player reveal these. If they do
not (my call): `trcdec` **refuses** a TRC file whose mode word is not `01 00 02 00`, prints the mode word, and asks
the owner to send a sample; nothing about the container is guessed. For codec testing and for the curious there
is a raw mode, `trcdec --raw -r RATE frames.bin out.wav`, which takes a bare frame stream without container.

**Licence.** LGPL-2.1-or-later, the licence of ffmpeg's `g723_1dec.c`, so that structure and helper code can be
shared in both directions. *(My call; MIT would be simpler for standalone users but would forbid borrowing from
ffmpeg.)*

**Repository.** `git init` in this folder. `SUMMARY.md` and `chatgpt_deep_research.md` contain private paths and
project history: they move to `notes/`, which is ignored by git; the public text is `README.md` and
`docs/format.md`. Where the public repository lives is Alex's decision at the end.

## Done means

- `file -m magic/panasonic-sd-voice x.VM1` names the format and codec; submission text for upstream is drafted.
- `trcdec` output is bit-identical to `trc.dll` on both public samples, all private files, and the synthetic
  streams; the test suite passes without the DLL.
- `docs/format.md` is enough for a third party to write a decoder.
- A clean local repository, ready to publish.

## Left to the builder

- Disassembly tooling. Nothing suitable is installed (only `objdump`); Ghidra headless or rizin unpacked into a
  scratch directory is fine, no system-wide installation.
- Internal structure of `trc.c`, naming, the exact form of the test runner.
- Order of attack inside the codec (suggested: bit unpacking → LSP → excitation → synthesis → post-filter, checking
  intermediate values against the DLL's memory where that is cheap).

## Risks

- **Effort is not known.** About 90 KB of code in the DLL, part of it encoder and C runtime. If the decode path
  proves much larger than a G.723.1-class decoder, stop and report before pushing on.
- **Bit-exactness may hinge on details** (saturation, rounding, the overflow flag). It is the acceptance criterion
  all the same: without it there is no objective test.
- **Legal:** reverse engineering for interoperability, published as an independent implementation, is the normal
  practice of ffmpeg; patents of the period (1995–2002) have expired. This is my reading, not legal advice.
