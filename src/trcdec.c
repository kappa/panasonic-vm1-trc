/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * trcdec: decode Panasonic SD Voice recordings (.VM1, TRC codec) to WAV.
 *
 * Exit status: 0 decoded, 1 usage or I/O error, 2 the input is not something
 * this program decodes.
 */
#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "trc.h"
#include "vm1.h"

static void put_le(uint8_t *p, uint32_t v, int bytes)
{
    while (bytes--) {
        *p++ = v & 0xff;
        v >>= 8;
    }
}

/* data_bytes of 0xffffffff means "until the end of the stream" */
static int write_wav_header(FILE *f, int sample_rate, uint32_t data_bytes)
{
    uint8_t h[44];

    memcpy(h, "RIFF....WAVEfmt ", 16);
    put_le(h + 4, data_bytes > 0xffffffff - 36 ? 0xffffffff : data_bytes + 36,
           4);
    put_le(h + 16, 16, 4);
    put_le(h + 20, 1, 2);                   /* PCM */
    put_le(h + 22, 1, 2);                   /* mono */
    put_le(h + 24, sample_rate, 4);
    put_le(h + 28, sample_rate * 2, 4);
    put_le(h + 32, 2, 2);
    put_le(h + 34, 16, 2);
    memcpy(h + 36, "data", 4);
    put_le(h + 40, data_bytes, 4);
    return fwrite(h, 1, sizeof(h), f) == sizeof(h);
}

static size_t read_full(FILE *f, uint8_t *buf, size_t size)
{
    size_t n = 0, r;

    while (n < size && (r = fread(buf + n, 1, size - n, f)) > 0)
        n += r;
    return n;
}

static int usage(void)
{
    fprintf(stderr,
            "usage: trcdec IN.vm1 OUT.wav\n"
            "       trcdec --raw -r RATE FRAMES OUT.wav\n"
            "Decodes a Panasonic SD Voice recording (TRC codec) to WAV. "
            "'-' is standard input or output.\n"
            "--raw takes TRC frames without a container, at the given sample "
            "rate.\n");
    return 1;
}

int main(int argc, char **argv)
{
    const char *in_name, *out_name;
    FILE *in, *out;
    TRCContext ctx;
    uint8_t block[VM1_BLOCK_SIZE];
    int raw = 0, rate = 0, to_stdout, failed = 0;
    unsigned long long frames = 0, limited = 0;
    size_t n, incomplete = 0;

    if (argc == 6 && !strcmp(argv[1], "--raw") && !strcmp(argv[2], "-r")) {
        raw  = 1;
        rate = atoi(argv[3]);
        if (rate < 1 || rate > 192000)
            return usage();
        argv += 3;
    } else if (argc != 3) {
        return usage();
    }
    in_name   = argv[1];
    out_name  = argv[2];
    to_stdout = !strcmp(out_name, "-");

    in = strcmp(in_name, "-") ? fopen(in_name, "rb") : stdin;
    if (!in) {
        perror(in_name);
        return 1;
    }

    if (!raw) {
        VM1Header h;

        memset(block, 0, sizeof(block));
        n = read_full(in, block, VM1_HEADER_SIZE);
        switch (vm1_parse_header(block, &h)) {
        case VM1_NOT_VM1:
            fprintf(stderr,
                    "trcdec: %s: not a Panasonic SD Voice (.VM1) file\n",
                    in_name);
            return 2;
        case VM1_OTHER_CODEC:
            fprintf(stderr,
                    "trcdec: %s: codec \"%s\" is not supported, only TRC%s\n",
                    in_name, h.codec,
                    strcmp(h.codec, "ADPCM2") ? "" :
                    " (for ADPCM2 see github.com/vvant/vm1-decoder)");
            return 2;
        case VM1_UNKNOWN_MODE:
            fprintf(stderr,
                    "trcdec: %s: unknown recording mode %02x %02x %02x %02x, "
                    "only 01 00 02 00 (HQ) is supported\n",
                    in_name, h.mode[0], h.mode[1], h.mode[2], h.mode[3]);
            return 2;
        }
        if (n < VM1_HEADER_SIZE)
            fprintf(stderr, "trcdec: %s: file ends inside the header\n",
                    in_name);
        rate = h.sample_rate;
    }

    if (!to_stdout && in != stdin) {
        struct stat si, so;

        if (!fstat(fileno(in), &si) && !stat(out_name, &so) &&
            si.st_dev == so.st_dev && si.st_ino == so.st_ino) {
            fprintf(stderr, "trcdec: %s: input and output are the same file\n",
                    out_name);
            return 1;
        }
    }
    out = to_stdout ? stdout : fopen(out_name, "wb");
    if (!out) {
        perror(out_name);
        return 1;
    }
    if (!write_wav_header(out, rate, 0xffffffff))
        failed = 1;

    trc_init(&ctx);
    while (!failed) {
        int16_t pcm[TRC_FRAME_SAMPLES];
        uint8_t bytes[2 * TRC_FRAME_SAMPLES];
        size_t pos = 0, size = VM1_FRAME_SIZE;
        int i;

        if (raw) {
            /* one frame per turn; its length follows from its first byte */
            if (read_full(in, block, 1) < 1)
                break;
            size = trc_frame_size(block[0]);
            n = 1 + read_full(in, block + 1, size - 1);
        } else {
            n = read_full(in, block, VM1_BLOCK_SIZE);
            if (n > VM1_FRAMES_PER_BLOCK * VM1_FRAME_SIZE)
                n = VM1_FRAMES_PER_BLOCK * VM1_FRAME_SIZE;
        }
        if (!n)
            break;
        for (; pos + size <= n; pos += size) {
            limited += trc_decode_frame(&ctx, block + pos, pcm);
            for (i = 0; i < TRC_FRAME_SAMPLES; i++)
                put_le(bytes + 2 * i, (uint16_t)pcm[i], 2);
            if (fwrite(bytes, 1, sizeof(bytes), out) != sizeof(bytes)) {
                failed = 1;
                break;
            }
            frames++;
        }
        if (pos < n)
            incomplete = n - pos;
    }
    if (ferror(in)) {
        perror(in_name);
        failed = 1;
    }

    if (!failed && !to_stdout &&
        frames <= 0xffffffff / (2 * TRC_FRAME_SAMPLES) &&
        (fseek(out, 0, SEEK_SET) ||
         !write_wav_header(out, rate, frames * 2 * TRC_FRAME_SAMPLES)))
        failed = 1;
    if (fclose(out) || failed) {
        fprintf(stderr, "trcdec: %s: write error\n", out_name);
        return 1;
    }

    if (incomplete)
        fprintf(stderr,
                "trcdec: %s: %lu bytes of an incomplete frame at the end were "
                "ignored\n", in_name, (unsigned long)incomplete);
    if (limited)
        fprintf(stderr,
                "trcdec: %s: %llu of %llu frames had out-of-range fields; the "
                "audio there may be wrong\n", in_name, limited, frames);
    return 0;
}
