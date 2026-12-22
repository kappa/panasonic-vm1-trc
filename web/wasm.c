/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * WebAssembly interface of the decoder, used by web/page.html.
 * The page copies a .VM1 file into a buffer, asks how many frames it holds
 * and gets the samples in a second buffer.
 */
#include <string.h>

#include "trc.h"
#include "vm1.h"

#define EXPORT(name) __attribute__((export_name(#name)))
#define PAGE 65536

extern unsigned char __heap_base;

static size_t    heap_used;   /* bytes handed out, from __heap_base on */
static VM1Header header;
static unsigned  limited;

/** Forget all buffers. */
EXPORT(reset) void wasm_reset(void)
{
    heap_used = 0;
}

/** A buffer of n bytes, or 0 if the memory cannot grow that far. */
EXPORT(alloc) void *wasm_alloc(size_t n)
{
    size_t base  = (size_t)&__heap_base;
    size_t start = (heap_used + 7) & ~(size_t)7;
    size_t have  = __builtin_wasm_memory_size(0) * PAGE - base;

    if (n > (size_t)-1 - base - start)
        return 0;
    if (start + n > have &&
        __builtin_wasm_memory_grow(0, (start + n - have + PAGE - 1) / PAGE) ==
        (size_t)-1)
        return 0;
    heap_used = start + n;
    return &__heap_base + start;
}

/**
 * Read the header of a .VM1 file. Returns the number of frames per channel,
 * or minus the VM1_* code of vm1_parse_header() if the file is not one this
 * decoder handles.
 */
EXPORT(probe) int wasm_probe(const uint8_t *in, size_t size)
{
    uint8_t first[VM1_HEADER_SIZE] = { 0 };
    size_t  data, used;
    int     ret;

    memcpy(first, in, size < sizeof(first) ? size : sizeof(first));
    ret     = vm1_parse_header(first, &header);
    limited = 0;
    if (ret != VM1_OK)
        return -ret;
    data = size > VM1_HEADER_SIZE ? size - VM1_HEADER_SIZE : 0;
    return (int)(data / (size_t)header.block_size) * header.block_frames +
           vm1_block_frames(&header, data % (size_t)header.block_size, &used);
}

/**
 * Decode the file last given to probe(). out must have room for 160 samples
 * per frame and channel; the channels' samples alternate in it.
 */
EXPORT(decode) void wasm_decode(const uint8_t *in, size_t size, int16_t *out)
{
    TRCContext ctx[VM1_MAX_CHANNELS];
    int16_t    pcm[TRC_FRAME_SAMPLES];
    size_t     pos, used;
    int        channels = header.channels, ch, i, left;

    for (ch = 0; ch < channels; ch++)
        trc_init(&ctx[ch]);
    for (pos = VM1_HEADER_SIZE; pos < size; pos += (size_t)header.block_size) {
        const uint8_t *p = in + pos;

        for (left = vm1_block_frames(&header, size - pos, &used); left;
             left--, out += TRC_FRAME_SAMPLES * channels) {
            for (ch = 0; ch < channels; ch++, p += header.frame_size) {
                limited += (unsigned)trc_decode_frame(&ctx[ch], p, pcm);
                for (i = 0; i < TRC_FRAME_SAMPLES; i++)
                    out[i * channels + ch] = pcm[i];
            }
        }
    }
}

/** Number of channels of the file last given to probe(). */
EXPORT(channels) int wasm_channels(void)
{
    return header.channels;
}

/** Whether its layout has been seen in a recorder's file. */
EXPORT(confirmed) int wasm_confirmed(void)
{
    return header.confirmed;
}

/** Its sample rate. */
EXPORT(rate) int wasm_rate(void)
{
    return header.sample_rate;
}

/** Number of frames in it that had out-of-range fields. */
EXPORT(limited) unsigned wasm_limited(void)
{
    return limited;
}

/** Its codec name: up to 8 characters, NUL-terminated. */
EXPORT(codec) const char *wasm_codec(void)
{
    return header.codec;
}
