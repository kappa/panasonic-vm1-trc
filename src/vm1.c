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
