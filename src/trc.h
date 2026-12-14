/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Decoder for the TRC speech codec ("Triple Rate CODER") of Panasonic SD Voice
 * recordings.
 * One frame of 11, 18, 24, 4 or 2 bytes decodes to 160 samples.
 */
#ifndef TRC_H
#define TRC_H

#include <stdint.h>

#define TRC_FRAME_SAMPLES  160
#define TRC_MAX_FRAME_SIZE 24

typedef struct TRCContext {
    int16_t  fcb_gain_idx;   /**< amplitude index of the last pulse vector */
    int16_t  pf_gain;        /**< postfilter gain control, Q12 */
    uint32_t seed;           /**< comfort noise generator */
    int16_t  sid_gain;       /**< gain index of the last silence descriptor */
    int16_t  cng_gain;       /**< current comfort noise gain */
    int16_t  prev_class;     /**< 1 speech, 2 silence descriptor, 0 nothing */
    int16_t  prev_lsp[10];   /**< LSP vector of the previous frame */
    int16_t  exc[144];       /**< past excitation */
    int16_t  syn_mem[10];    /**< synthesis filter memory */
    int16_t  pf_mem[10];     /**< postfilter memory */
} TRCContext;

/** Reset the decoder. Call before the first frame of every stream. */
void trc_init(TRCContext *c);

/**
 * Size in bytes of the frame that starts with first_byte: 11, 18, 24, 4 or 2.
 */
int trc_frame_size(uint8_t first_byte);

/**
 * Decode one frame to 160 samples.
 * Returns 0, or 1 if a field of the frame was outside its valid range and had
 * to be limited.
 */
int trc_decode_frame(TRCContext *c, const uint8_t *frame,
                     int16_t pcm[TRC_FRAME_SAMPLES]);

#endif /* TRC_H */
