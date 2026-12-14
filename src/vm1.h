/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * The .VM1 container of Panasonic SD Voice recordings, as far as TRC in HQ mode
 * needs it. See docs/format.md.
 */
#ifndef VM1_H
#define VM1_H

#include <stdint.h>

#define VM1_HEADER_SIZE      0x200
#define VM1_BLOCK_SIZE       512   /* audio comes in blocks of this size, */
#define VM1_FRAMES_PER_BLOCK 21    /* each holding this many frames */
#define VM1_FRAME_SIZE       24    /* of this size, then 8 bytes of padding */

enum { VM1_OK = 0, VM1_NOT_VM1, VM1_OTHER_CODEC, VM1_UNKNOWN_MODE };

typedef struct {
    char    codec[9];      /**< name from the header, NUL-terminated */
    uint8_t mode[4];       /**< the four bytes at 0x22 */
    int     sample_rate;   /**< set for VM1_OK only */
} VM1Header;

/**
 * Fills h as far as the header is understood and returns one of the values
 * above.
 */
int vm1_parse_header(const uint8_t hdr[VM1_HEADER_SIZE], VM1Header *h);

#endif /* VM1_H */
