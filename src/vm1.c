/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include <string.h>

#include "trc.h"
#include "vm1.h"

int vm1_parse_header(const uint8_t hdr[VM1_HEADER_SIZE], VM1Header *h)
{
    static const char    magic[]    = "\002\000Panasonic SD Voice";
    int rate;

    memset(h, 0, sizeof(*h));
    if (memcmp(hdr, magic, sizeof(magic) - 1))
        return VM1_NOT_VM1;
    memcpy(h->codec, hdr + 0x1a, 8);
    memcpy(h->mode, hdr + 0x22, 4);
    if (strcmp(h->codec, "TRC"))
        return VM1_OTHER_CODEC;
    /* 0, 1, 2: mono at the low, medium and high rate; 8, 9, 10: stereo */
    rate = h->mode[2] & 7;
    if (h->mode[0] != 1 || h->mode[1] || h->mode[3] || (h->mode[2] & ~8) > 2)
        return VM1_UNKNOWN_MODE;
    h->channels     = h->mode[2] & 8 ? 2 : 1;
    h->sample_rate  = rate == 2 ? 12000 : 8000;
    h->frame_size   = trc_frame_size((uint8_t)(rate << 6));
    h->block_size   = rate ? 512 : 528;
    h->block_frames = h->block_size / (h->frame_size * h->channels);
    h->confirmed    = h->mode[2] == 2;
    return VM1_OK;
}

int vm1_block_frames(const VM1Header *h, size_t size, size_t *used)
{
    size_t unit = (size_t)h->frame_size * h->channels;

    *used = size < h->block_frames * unit ? size : h->block_frames * unit;
    return (int)(*used / unit);
}

static uint32_t rb32(const uint8_t *p)
{
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 |
           p[3];
}

int vm1_parse_track(const uint8_t rec[VM1_TRACK_SIZE], VM1Track *t)
{
    memset(t, 0, sizeof(*t));
    if (rec[0] != 'M' || rec[1] != '4')
        return -1;
    t->number      = rec[2] << 8 | rec[3];
    t->duration_ms = rb32(rec + 0x0c);
    t->data_size   = rb32(rec + 0x40);
    memcpy(t->date, rec + 0x51, sizeof(t->date));
    memcpy(t->title, rec + 0x101, sizeof(t->title) - 1);
    return 0;
}
