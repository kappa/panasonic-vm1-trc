/* SPDX-License-Identifier: LGPL-2.1-or-later */
#include <string.h>

#include "vm1.h"

int vm1_parse_header(const uint8_t hdr[VM1_HEADER_SIZE], VM1Header *h)
{
    static const char    magic[]    = "\002\000Panasonic SD Voice";
    static const uint8_t hq_mode[4] = { 1, 0, 2, 0 };

    memset(h, 0, sizeof(*h));
    if (memcmp(hdr, magic, sizeof(magic) - 1))
        return VM1_NOT_VM1;
    memcpy(h->codec, hdr + 0x1a, 8);
    memcpy(h->mode, hdr + 0x22, 4);
    if (strcmp(h->codec, "TRC"))
        return VM1_OTHER_CODEC;
    if (memcmp(h->mode, hq_mode, sizeof(hq_mode)))
        return VM1_UNKNOWN_MODE;
    h->sample_rate = 12000;
    return VM1_OK;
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
