/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * trcdec: decode Panasonic SD Voice recordings (.VM1, TRC codec) to WAV.
 *
 * Exit status: 0 decoded, 1 usage or I/O error, 2 the input is not something
 * this program decodes.
 */
#define _POSIX_C_SOURCE 200809L
#define ISSUES "https://github.com/kappa/panasonic-vm1-trc/issues"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#include <windows.h>
#endif

#include "trc.h"
#include "vm1.h"

/** Standard input and output are text streams on Windows until told otherwise. */
static void set_binary(FILE *f)
{
#ifdef _WIN32
    _setmode(_fileno(f), _O_BINARY);
#else
    (void)f;
#endif
}

/** Whether writing out_name would overwrite the open input. */
static int same_file(FILE *in, const char *in_name, const char *out_name)
{
#ifdef _WIN32
    /* stat() gives no inode numbers there; an output that cannot be opened does not exist yet */
    BY_HANDLE_FILE_INFORMATION a, b;
    HANDLE hi = (HANDLE)_get_osfhandle(_fileno(in));
    HANDLE ho = CreateFileA(out_name, 0,
                            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                            NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    int same;

    (void)in_name;
    if (ho == INVALID_HANDLE_VALUE)
        return 0;
    same = GetFileInformationByHandle(hi, &a) &&
           GetFileInformationByHandle(ho, &b) &&
           a.dwVolumeSerialNumber == b.dwVolumeSerialNumber &&
           a.nFileIndexHigh == b.nFileIndexHigh &&
           a.nFileIndexLow == b.nFileIndexLow;
    CloseHandle(ho);
    return same;
#else
    struct stat si, so;

    (void)in_name;
    return !fstat(fileno(in), &si) && !stat(out_name, &so) &&
           si.st_dev == so.st_dev && si.st_ino == so.st_ino;
#endif
}

static void put_le(uint8_t *p, uint32_t v, int bytes)
{
    while (bytes--) {
        *p++ = v & 0xff;
        v >>= 8;
    }
}

/* data_bytes of 0xffffffff means "until the end of the stream" */
static int write_wav_header(FILE *f, int sample_rate, int channels,
                            uint32_t data_bytes)
{
    uint8_t h[44];

    memcpy(h, "RIFF....WAVEfmt ", 16);
    put_le(h + 4, data_bytes > 0xffffffff - 36 ? 0xffffffff : data_bytes + 36,
           4);
    put_le(h + 16, 16, 4);
    put_le(h + 20, 1, 2);                   /* PCM */
    put_le(h + 22, channels, 2);
    put_le(h + 24, sample_rate, 4);
    put_le(h + 28, sample_rate * 2 * channels, 4);
    put_le(h + 32, 2 * channels, 2);
    put_le(h + 34, 16, 2);
    memcpy(h + 36, "data", 4);
    put_le(h + 40, data_bytes, 4);
    return fwrite(h, 1, sizeof(h), f) == sizeof(h);
}

static size_t read_full(FILE *f, uint8_t *buf, size_t size)
{
    size_t n = 0;

    while (n < size && !ferror(f) && !feof(f))
        n += fread(buf + n, 1, size - n, f);
    return n;
}

static int usage(void)
{
    fprintf(stderr,
            "usage: trcdec IN.vm1 OUT.wav\n"
            "       trcdec --raw -r RATE FRAMES OUT.wav\n"
            "       trcdec --info FILE...\n"
            "Decodes a Panasonic SD Voice recording (TRC codec) to WAV. "
            "'-' is standard input or output.\n"
            "--raw takes TRC frames without a container, at the given sample "
            "rate.\n"
            "--info describes .VM1 recordings and SD_VOICE.TKM track "
            "indexes.\n");
    return 1;
}

/** Print a string from a file: bytes outside printable ASCII as \\xNN. */
static void print_escaped(const char *s)
{
    for (; *s; s++) {
        unsigned char ch = (unsigned char)*s;

        if (ch >= 0x20 && ch < 0x7f && ch != '\\')
            putchar(ch);
        else
            printf("\\x%02x", ch);
    }
}

/** Describe a .VM1 recording or an SD_VOICE.TKM track index on stdout. */
static int info(const char *name)
{
    uint8_t buf[VM1_TRACK_SIZE];
    FILE *f = fopen(name, "rb");
    VM1Header h;
    VM1Track t;
    size_t n;
    unsigned long long data, frames;
    size_t used;
    int ret;

    if (!f) {
        perror(name);
        return 1;
    }
    memset(buf, 0, sizeof(buf));
    n = read_full(f, buf, sizeof(buf));

    if (n >= 2 && !vm1_parse_track(buf, &t)) {
        for (; n == sizeof(buf) && !vm1_parse_track(buf, &t);
             n = read_full(f, buf, sizeof(buf))) {
            const uint8_t *d = t.date;

            printf("%s: track %d, %02x%02x-%02x-%02x %02x:%02x:%02x, "
                   "%.1f s, %lu bytes, \"", name, t.number, d[0], d[1], d[2],
                   d[3], d[4], d[5], d[6], t.duration_ms / 1000.0,
                   (unsigned long)t.data_size);
            print_escaped(t.title);
            printf("\"\n");
        }
        fclose(f);
        if (n) {
            fprintf(stderr, "trcdec: %s: track index ends inside a record\n",
                    name);
            return 2;
        }
        return 0;
    }

    ret = vm1_parse_header(buf, &h);
    if (ret == VM1_NOT_VM1 || n < 0x26) {
        fprintf(stderr, "trcdec: %s: neither a Panasonic SD Voice recording "
                "nor a track index\n", name);
        fclose(f);
        return 2;
    }
    printf("%s: ", name);
    print_escaped(h.codec);
    if (ret != VM1_OK) {
        printf(", mode %02x %02x %02x %02x, not decoded by trcdec\n",
               h.mode[0], h.mode[1], h.mode[2], h.mode[3]);
        fclose(f);
        return 0;
    }
    data = n > VM1_HEADER_SIZE ? n - VM1_HEADER_SIZE : 0;
    do {
        n     = read_full(f, buf, sizeof(buf));
        data += n;
    } while (n);
    fclose(f);
    frames = data / h.block_size * h.block_frames +
             vm1_block_frames(&h, data % h.block_size, &used);
    printf(", %d Hz %s, %llu frames, %.1f s%s\n", h.sample_rate,
           h.channels == 2 ? "stereo" : "mono", frames,
           (double)frames * TRC_FRAME_SAMPLES / h.sample_rate,
           h.confirmed ? "" :
           ", layout not confirmed with a recorder's file");
    return 0;
}

/** Decode the open input to a WAV file. Returns the exit status. */
static int decode(FILE *in, const char *in_name, const char *out_name, int raw,
                  int rate)
{
    FILE *out;
    TRCContext ctx[VM1_MAX_CHANNELS];
    VM1Header h;
    uint8_t block[VM1_MAX_BLOCK_SIZE];   /* the header fits as well */
    int to_stdout = !strcmp(out_name, "-"), failed = 0, channels = 1, ch;
    unsigned long long frames = 0, limited = 0;
    size_t n, incomplete = 0;

    if (!raw) {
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
                    "trcdec: %s: unknown recording mode %02x %02x %02x %02x. "
                    "Such a file is wanted: " ISSUES "\n",
                    in_name, h.mode[0], h.mode[1], h.mode[2], h.mode[3]);
            return 2;
        default:
            break;
        }
        if (n < VM1_HEADER_SIZE)
            fprintf(stderr, "trcdec: %s: file ends inside the header\n",
                    in_name);
        rate     = h.sample_rate;
        channels = h.channels;
        if (!h.confirmed)
            fprintf(stderr,
                    "trcdec: %s: a %s recording at the %s rate. This layout "
                    "is known from Panasonic's software but not confirmed "
                    "with a recorder's file. Please report whether the "
                    "result sounds right: " ISSUES "\n", in_name,
                    channels == 2 ? "stereo" : "mono",
                    h.frame_size == 11 ? "low" :
                    h.frame_size == 18 ? "medium" : "high");
    }

    if (!to_stdout && in != stdin && same_file(in, in_name, out_name)) {
        fprintf(stderr, "trcdec: %s: input and output are the same file\n",
                out_name);
        return 1;
    }
    if (to_stdout)
        set_binary(stdout);
    out = to_stdout ? stdout : fopen(out_name, "wb");
    if (!out) {
        perror(out_name);
        return 1;
    }
    if (!write_wav_header(out, rate, channels, 0xffffffff))
        failed = 1;

    for (ch = 0; ch < channels; ch++)
        trc_init(&ctx[ch]);
    while (!failed) {
        int16_t pcm[TRC_FRAME_SAMPLES];
        uint8_t bytes[2 * TRC_FRAME_SAMPLES * VM1_MAX_CHANNELS];
        size_t pos = 0, size, used;
        int i, left;

        if (raw) {
            /* one frame per turn; its length follows from its first byte */
            if (read_full(in, block, 1) < 1)
                break;
            size = trc_frame_size(block[0]);
            used = n = 1 + read_full(in, block + 1, size - 1);
            left = n == size;
        } else {
            n    = read_full(in, block, (size_t)h.block_size);
            size = (size_t)h.frame_size;
            left = vm1_block_frames(&h, n, &used);
        }
        if (!n)
            break;
        for (; left; left--) {
            for (ch = 0; ch < channels; ch++, pos += size) {
                limited += trc_decode_frame(&ctx[ch], block + pos, pcm);
                for (i = 0; i < TRC_FRAME_SAMPLES; i++)
                    put_le(bytes + 2 * (i * channels + ch), (uint16_t)pcm[i],
                           2);
            }
            size_t out_size = 2 * TRC_FRAME_SAMPLES * (size_t)channels;

            if (fwrite(bytes, 1, out_size, out) != out_size) {
                failed = 1;
                break;
            }
            frames++;
        }
        if (pos < used)
            incomplete = used - pos;
    }
    if (ferror(in)) {
        perror(in_name);
        if (!to_stdout)
            fclose(out);
        return 1;
    }

    if (!failed && !to_stdout &&
        frames <= 0xffffffff / (2 * TRC_FRAME_SAMPLES * channels) &&
        (fseek(out, 0, SEEK_SET) ||
         !write_wav_header(out, rate, channels,
                           (uint32_t)(frames * 2 * TRC_FRAME_SAMPLES *
                                      channels))))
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

int main(int argc, char **argv)
{
    const char *in_name;
    FILE *in;
    int raw = 0, rate = 0, from_stdin, ret;

    if (argc >= 3 && !strcmp(argv[1], "--info")) {
        int i;

        ret = 0;
        for (i = 2; i < argc; i++) {
            int r = info(argv[i]);

            if (r > ret)
                ret = r;
        }
        return ret;
    }
    if (argc == 6 && !strcmp(argv[1], "--raw") && !strcmp(argv[2], "-r")) {
        raw  = 1;
        char *end;
        long r = strtol(argv[3], &end, 10);

        if (*end || end == argv[3] || r < 1 || r > 192000)
            return usage();
        rate = (int)r;
        argv += 3;
    } else if (argc != 3) {
        return usage();
    }
    in_name = argv[1];

    from_stdin = !strcmp(in_name, "-");
    if (from_stdin)
        set_binary(stdin);
    in         = from_stdin ? stdin : fopen(in_name, "rb");
    if (!in) {
        perror(in_name);
        return 1;
    }
    ret = decode(in, in_name, argv[2], raw, rate);
    if (!from_stdin)
        fclose(in);
    return ret;
}
