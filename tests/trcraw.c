/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Test tool: decode a bare stream of TRC frames to raw PCM (s16le).
 *   trcraw [--fixed24] FRAMES.bin OUT.pcm
 * With --fixed24 every frame occupies 24 bytes whatever its type, as in an HQ
 * .VM1 file.
 * Same contract as tools/oracle.sh, which does this with Panasonic's DLL.
 */
#include <stdio.h>
#include <string.h>

#include "trc.h"

int main(int argc, char **argv)
{
    uint8_t frame[TRC_MAX_FRAME_SIZE];
    int16_t pcm[TRC_FRAME_SAMPLES];
    uint8_t bytes[2 * TRC_FRAME_SAMPLES];
    TRCContext ctx;
    FILE *in, *out;
    int fixed = 0, limited = 0, i;

    if (argc > 1 && !strcmp(argv[1], "--fixed24")) {
        fixed = 1;
        argv++;
        argc--;
    }
    if (argc != 3) {
        fprintf(stderr, "usage: trcraw [--fixed24] FRAMES.bin OUT.pcm\n");
        return 1;
    }
    in = fopen(argv[1], "rb");
    if (!in) {
        perror(argv[1]);
        return 1;
    }
    out = fopen(argv[2], "wb");
    if (!out) {
        perror(argv[2]);
        fclose(in);
        return 1;
    }
    trc_init(&ctx);
    while (fread(frame, 1, 1, in) == 1) {
        size_t size = fixed ? 24 : (size_t)trc_frame_size(frame[0]);
        if (fread(frame + 1, 1, size - 1, in) != size - 1)
            break;
        limited += trc_decode_frame(&ctx, frame, pcm);
        for (i = 0; i < TRC_FRAME_SAMPLES; i++) {
            bytes[2 * i]     = (uint8_t)((uint16_t)pcm[i] & 0xff);
            bytes[2 * i + 1] = (uint8_t)((uint16_t)pcm[i] >> 8);
        }
        if (fwrite(bytes, sizeof(bytes), 1, out) != 1)
            break;
    }
    fclose(in);
    if (limited)
        fprintf(stderr, "trcraw: %d frames had out-of-range fields\n", limited);
    return fclose(out) ? 1 : 0;
}
