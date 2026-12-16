/* SPDX-License-Identifier: LGPL-2.1-or-later */
/*
 * Decoder for the TRC speech codec ("Triple Rate CODER", DSP Group) as used in
 * Panasonic SD Voice (.VM1) recordings. See docs/format.md.
 */
#include <string.h>

#include "trc.h"
#include "trc_tables.h"

#define LAG_MAX      143  /* the excitation history is LAG_MAX + 1 samples */
#define SID_GAIN_MAX 25

/** Parameters of one subframe as carried in the bitstream. */
typedef struct {
    int16_t lag;       /**< pitch lag, 18..143 */
    int16_t acb_gain;  /**< index of the adaptive codebook tap vector */
    int16_t grid;      /**< first position of the pulses */
    int16_t amp;       /**< amplitude index, relative to a prediction */
    int16_t sign;      /**< signs of the four pulses */
    int16_t sign3;     /**< type 2: signs of the three extra pulses */
    int16_t pos;       /**< positions of the four pulses, one combined index */
    int16_t pos3;      /**< type 2: positions of the three extra pulses */
} TRCSubframe;

typedef struct {
    int16_t cls;       /**< 1 speech, 2 silence descriptor, 0 nothing sent */
    int16_t sid_gain;
    int16_t lsp[3];
    TRCSubframe sub[4];
} TRCFrame;

static int32_t sat32(int64_t x)
{
    if (x > INT32_MAX) return INT32_MAX;
    if (x < INT32_MIN) return INT32_MIN;
    return (int32_t)x;
}

/* ---- bitstream ---- */

typedef struct {
    const uint8_t *buf;
    int pos;
} BitReader;

static int get_bits(BitReader *b, int n)
{
    int v = 0;
    while (n--) {
        v = (v << 1) | ((b->buf[b->pos >> 3] >> (7 - (b->pos & 7))) & 1);
        b->pos++;
    }
    return v;
}

static int frame_type(uint8_t first)
{
    int t = first >> 6;
    if (t == 3 && (first & 0x20))
        t = 4;
    return t;
}

/** Lag of a subframe coded relative to the previous one. */
static int lag_base(int lag)
{
    int base = lag - 1;
    if (base < 18)
        base = 18;
    if (lag + 2 > 142)
        base = 140;
    return base;
}

static int unpack_frame(const uint8_t *buf, TRCFrame *f)
{
    BitReader b = { buf, 2 };
    int type = frame_type(buf[0]);
    int nsub = type == 0 ? 2 : 4;
    int i, v;

    memset(f, 0, sizeof(*f));
    f->cls = type == 3 ? 2 : type == 4 ? 0 : 1;
    if (type == 4)
        return type;
    if (type == 3)
        b.pos = 3;

    for (i = 0; i < 3; i++)
        f->lsp[i] = get_bits(&b, 7);
    if (type == 3) {
        f->sid_gain = get_bits(&b, 5);
        return type;
    }

    f->sub[0].lag = get_bits(&b, 7) + 18;
    if (type == 0) {
        v = get_bits(&b, 12);
        f->sub[0].pos = ((v / 209) & 255) << 8;
        f->sub[1].pos = ((v % 209 / 11) & 255) << 8;
        f->sub[1].lag = f->sub[0].lag - v % 209 % 11 + 5;
    } else {
        f->sub[1].lag = lag_base(f->sub[0].lag) + get_bits(&b, 2);
        f->sub[2].lag = f->sub[0].lag - get_bits(&b, 4) + 7;
        f->sub[3].lag = lag_base(f->sub[2].lag) + get_bits(&b, 2);
    }
    for (i = 0; i < nsub; i++) {
        f->sub[i].acb_gain = get_bits(&b, 5);
        f->sub[i].amp      = get_bits(&b, 4);
    }

    if (type == 0) {
        for (i = 0; i < 2; i++) f->sub[i].grid = get_bits(&b, 2);
        for (i = 0; i < 2; i++) f->sub[i].sign   = get_bits(&b, 4);
        for (i = 0; i < 2; i++) f->sub[i].pos += get_bits(&b, 8);
    } else if (type == 1) {
        for (i = 0; i < 4; i++) f->sub[i].grid = get_bits(&b, 1);
        for (i = 0; i < 4; i++) f->sub[i].sign   = get_bits(&b, 4);
        for (i = 0; i < 4; i++) f->sub[i].pos  = get_bits(&b, 10);
        for (i = 0; i < 4; i += 2) {
            v = get_bits(&b, 5);
            f->sub[i].pos     += (v / 5) << 10;
            f->sub[i + 1].pos += (v % 5) << 10;
        }
    } else {
        for (i = 0; i < 4; i++) {
            f->sub[i].sign = get_bits(&b, 4);
            f->sub[i].sign3 = get_bits(&b, 3);
        }
        for (i = 0; i < 4; i++) {
            f->sub[i].pos = get_bits(&b, 10);
            f->sub[i].pos3  = get_bits(&b, 7);
        }
        for (i = 0; i < 4; i += 2) {
            v = get_bits(&b, 11);
            f->sub[i].pos3      += (v / 225) << 7;
            f->sub[i].pos     += (v % 225 / 45) << 10;
            f->sub[i + 1].pos3  += (v % 225 % 45 / 5) << 7;
            f->sub[i + 1].pos += (v % 225 % 45 % 5) << 10;
        }
    }
    return type;
}

/* ---- spectral envelope ---- */

/**
 * LSP vector of the frame from its three codebook indices and the previous
 * frame's vector.
 */
static void decode_lsp(const int16_t idx[3], const int16_t *prev, int16_t *lsp)
{
    int i, pass;

    memcpy(lsp,     trc_lsp_cb0[idx[0]], 3 * sizeof(*lsp));
    memcpy(lsp + 3, trc_lsp_cb1[idx[1]], 3 * sizeof(*lsp));
    memcpy(lsp + 6, trc_lsp_cb2[idx[2]], 4 * sizeof(*lsp));
    for (i = 0; i < 10; i++)
        lsp[i] += trc_lsp_mean[i] +
                  ((trc_lsp_pred[i] * (prev[i] - trc_lsp_mean[i]) + 0x4000)
                   >> 15);

    /* keep the frequencies ordered and apart */
    for (pass = 0; pass < 4; pass++) {
        int stable = 1;
        if (lsp[0] < 0x180)  lsp[0] = 0x180;
        if (lsp[9] > 0x7a80) lsp[9] = 0x7a80;
        for (i = 0; i < 9; i++) {
            int t = (lsp[i] - lsp[i + 1] + 0x140) >> 1;
            if (t > 0) {
                lsp[i]     -= t;
                lsp[i + 1] += t;
            }
        }
        for (i = 0; i < 9; i++)
            if (lsp[i + 1] - lsp[i] - 0x120 < 0)
                stable = 0;
        if (stable)
            return;
    }
    memcpy(lsp, prev, 10 * sizeof(*lsp));
}

/**
 * LSP vector for subframe i of nsub: linear interpolation between the previous
 * and the current frame.
 */
static void interpolate_lsp(const int16_t *cur, const int16_t *prev, int nsub,
                            int i, int16_t *out)
{
    int w = (i + 1) * (0x10000 >> (nsub / 2 + 1));
    int k;

    for (k = 0; k < 10; k++)
        out[k] = sat32((int64_t)prev[k] * 65536 - 2 * w * prev[k] +
                       2 * w * cur[k] + 0x8000) >> 16;
}

/** 32x16 bit multiplication keeping 31 fractional bits */
static int64_t mul32_16(int32_t x, int16_t y)
{
    return 2 * (int64_t)((x >> 16) * y) + (((x & 0xffff) * y) >> 15);
}

/**
 * Convert LSP frequencies to the coefficients of the synthesis filter, in
 * place.
 * Returns 1 if a frequency was negative: the original then reads in front of
 * its cosine table.
 */
static int lsp_to_lpc(int16_t *lpc)
{
    int32_t f1[6], f2[6];
    int limited = 0;
    int i, j;

    /* minus cosine of each frequency, Q15, by table lookup and interpolation */
    for (j = 0; j < 10; j++) {
        if (lpc[j] < 0) {
            lpc[j]  = 0;
            limited = 1;
        }
        int idx  = lpc[j] >> 8;
        int frac = ((lpc[j] & 0xff) << 7) + 0x40;
        int64_t r = 2 * (int64_t)frac * (trc_cos[idx] - trc_cos[idx + 1]) -
                    (int64_t)trc_cos[idx] * 65536;
        lpc[j] = sat32(2 * r + 0x8000) >> 16;
    }

    f1[0] = f2[0] = 1 << 24;
    f1[1] = (lpc[0] + lpc[2]) * 1024;
    f2[1] = (lpc[1] + lpc[3]) * 1024;
    f1[2] = ((sat32(2 * (int64_t)lpc[0] * lpc[2]) >> 5) + 0x2000000) & ~1;
    f2[2] = ((sat32(2 * (int64_t)lpc[1] * lpc[3]) >> 5) + 0x2000000) & ~1;

    for (i = 2; i < 5; i++) {
        int16_t a = lpc[2 * i], b = lpc[2 * i + 1];
        f1[i + 1] = sat32((mul32_16(f1[i], a) + f1[i - 1]) * 2);
        f2[i + 1] = sat32((mul32_16(f2[i], b) + f2[i - 1]) * 2);
        for (j = i; j >= 2; j--) {
            f1[j] = sat32(2 * mul32_16(f1[j - 1], a) + f1[j - 2] + f1[j]);
            f2[j] = sat32(2 * mul32_16(f2[j - 1], b) + f2[j - 2] + f2[j]);
        }
        f1[1] = sat32((int64_t)f1[1] + a * 1024);
        f2[1] = sat32((int64_t)f2[1] + b * 1024);
    }

    for (i = 0; i < 5; i++) {
        int64_t s = (int64_t)f1[i] + f1[i + 1];
        int64_t d = (int64_t)f2[i] - f2[i + 1];
        lpc[i]     = sat32((((d - s) * 16) + 0x8000) & ~(int64_t)0xffff) >> 16;
        lpc[9 - i] = sat32((((-d - s) * 16) + 0x8000) & ~(int64_t)0xffff) >> 16;
    }
    return limited;
}

/* ---- excitation ---- */

/**
 * Adaptive codebook: the past excitation at the pitch lag, through a three-tap
 * filter. exc[-144..-1] is history.
 */
static void adaptive_codebook(int16_t *exc, const TRCSubframe *s, int len)
{
    const int16_t *g = trc_acb_gain[s->acb_gain];
    int n;

    for (n = 0; n < len + 1 - s->lag; n++)
        exc[n] = exc[n - s->lag];
    for (n = len - 1; n >= 0; n--) {
        const int16_t *p = exc + n - s->lag;
        int64_t acc = 2 * ((int64_t)g[0] * p[-1] + g[1] * p[0] + g[2] * p[1]);
        exc[n] = sat32(acc * 2 + 0x8000) >> 16;
    }
}

static int16_t sat16(int x)
{
    return x > 32767 ? 32767 : x < -32768 ? -32768 : x;
}

/**
 * Place up to npulses pulses on the positions first, first + step, ...
 * according to a combinatorial index.
 */
static void place_pulses(int16_t *cb, int len, int first, int step, int npulses,
                         int index, int signs, int amp)
{
    int row = 4 - npulses;
    int sign_bit = 1 << (npulses - 1);
    int n, k;

    for (n = first, k = 0; n < len && npulses; n += step, k++) {
        index -= trc_comb[row][k];
        if (index < 0) {
            index += trc_comb[row][k];
            row++;
            cb[n]  = (signs & sign_bit) ? -amp : amp;
            signs <<= 1;
            npulses--;
        }
    }
}

/**
 * Fixed codebook: a few pulses of equal amplitude, repeated at the pitch lag,
 * added to the excitation.
 */
static void fixed_codebook(int16_t *exc, const TRCSubframe *s,
                           int16_t *gain_idx, int type, int len)
{
    const int16_t *g = trc_acb_gain[s->acb_gain];
    int16_t cb[80] = { 0 };
    int n, v, amp;

    /*
     * the amplitude index is coded relative to a prediction from the previous
     * subframe
     */
    v = (((*gain_idx - 7) * 0x6000 + 0x4000) >> 15) + 7;
    v = v < 7 ? 7 : v > 17 ? 17 : v;
    v += s->amp - 7;
    *gain_idx = v < 0 ? 0 : v > 25 ? 25 : v;
    amp = trc_fcb_gain[*gain_idx];

    place_pulses(cb, len, s->grid, type == 2 ? 2 : 4 >> type, 4, s->pos,
                 s->sign, amp);
    if (type == 2)
        place_pulses(cb, len, 1, 2, 3, s->pos3, s->sign3, amp);

    if (s->lag < len) {
        cb[s->lag - 1] = sat16(cb[s->lag - 1] +
                               ((cb[0] * g[2] + 0x4000) >> 15));
        cb[s->lag]     = sat16(cb[s->lag] +
                               ((cb[0] * g[1] + cb[1] * g[2] + 0x4000) >> 15));
        for (n = s->lag + 1; n < len; n++) {
            const int16_t *p = cb + n - s->lag;
            cb[n] = sat16(cb[n] + ((p[-1] * g[0] + p[0] * g[1] + p[1] * g[2] +
                                    0x4000) >> 15));
        }
    }
    for (n = 0; n < len; n++)
        exc[n] = sat16(exc[n] + cb[n]);
}

/* ---- synthesis ---- */

/**
 * All-pole synthesis filter, in place. buf[-10..-1] holds the previous output;
 * lpc is Q13.
 */
static void synthesis_filter(int16_t *buf, const int16_t *lpc, int len)
{
    int n, k;

    for (n = 0; n < len; n++) {
        int64_t acc = (int64_t)buf[n] * 8192;
        for (k = 0; k < 10; k++)
            acc += lpc[k] * buf[n - 1 - k];
        buf[n] = sat32(acc * 8 + 0x8000) >> 16;
    }
}

/** Round the high half of a 64-bit accumulator to 16 bits with saturation. */
static int16_t round16(int64_t acc)
{
    return sat32((acc + 0x8000) & ~(int64_t)0xffff) >> 16;
}

/** sqrt(x / 2) for 0 <= x < 2^31 */
static int isqrt(int32_t x)
{
    int res = 0, bit;

    for (bit = 0x4000; bit; bit >>= 1) {
        int t = res + bit;
        if (2 * (int64_t)t * t <= x)
            res = t;
    }
    return res;
}

/**
 * Left shift that brings m > 0 into [2^30, 2^31); negative for a right shift.
 */
static int norm_shift(int64_t m)
{
    int s = 0;

    if (!m)
        return 0;
    for (; m >= ((int64_t)1 << 31); s--)
        m >>= 1;
    for (; m < (1 << 30); s++)
        m <<= 1;
    return s;
}

static int64_t shift64(int64_t v, int s)
{
    return s < 0 ? v >> -s : v * ((int64_t)1 << s);
}

/** num / (2 * den), limited to 15 bits */
static int div15(int64_t num, int den)
{
    if (den < 1 || num < 0 || (num >> 1) / den > 0x7fff)
        return 0x7fff;
    return (num >> 1) / den;
}

/**
 * Formant postfilter with tilt compensation and gain control.
 * syn[-10..-1] and out[-10..-1] hold history. Finished sample n is stored at
 * out[n - 10], so after the
 * call out[-10..len-11] is the output and out[len-10..len-1] is the filter
 * history for the next call.
 */
static void postfilter(int16_t *out, const int16_t *syn, const int16_t *lpc,
                       int16_t *gain, int type, int len)
{
    int16_t num[10], den[10], h[40] = { 0 };
    int64_t r0 = 0, r1 = 0, e_in = 1, e_out = 1;
    int tilt, n, k, shift, a, b, g;

    for (k = 0; k < 10; k++) {
        num[k] = (trc_pf_num[type][k] * lpc[k] + 0x4000) >> 15;
        den[k] = (trc_pf_den[k] * lpc[k] + 0x4000) >> 15;
    }

    /* tilt of the filter from the start of its impulse response */
    h[10] = 0x2000;
    memcpy(h + 11, num, sizeof(num));
    synthesis_filter(h + 10, den, 30);
    for (n = 10; n < 40; n++)
        r0 += h[n] * h[n];
    for (n = 11; n < 40; n++)
        r1 += h[n - 1] * h[n];
    r0 = sat32(2 * r0) >> 16;
    r1 = 2 * r1 + ((2 * r1) >> 4);
    if (r1 < 0)
        r1 = 0;
    tilt = div15(r1, r0);

    for (n = 0; n < len; n++) {
        int64_t acc = 0;
        for (k = 0; k < 10; k++)
            acc += (int64_t)num[k] * syn[n - 1 - k] + den[k] * out[n - 1 - k];
        acc = acc * 8 + (int64_t)syn[n] * 65536;
        out[n]      = round16(acc);
        out[n - 10] = round16(acc - 2 * out[n - 1] * tilt);
    }

    /* bring the energy back to that of the input, smoothly */
    for (n = 0; n < len; n++) {
        e_in  += (2 * (int64_t)syn[n] * syn[n]) >> 5;
        e_out += (2 * (int64_t)out[n - 10] * out[n - 10]) >> 5;
    }
    e_in = sat32(e_in);
    shift = norm_shift(e_in > e_out ? e_in : e_out);
    a = isqrt(sat32(shift64(e_in, shift)));
    b = isqrt(sat32(shift64(e_out, shift)));
    g = div15((int64_t)a * 512, b);

    for (n = -10; n < len - 10; n++) {
        *gain  = sat32(((2 * (int64_t)*gain * 0x7800 + 0x8000) &
                        ~(int64_t)0xffff) + (int64_t)g * 65536) >> 16;
        out[n] = round16((int64_t)32 * out[n] * *gain);
    }
}

/* ---- pitch postfilter ---- */

static int mult15(int a, int b)
{
    return sat32(2 * (int64_t)a * b) >> 16;
}

static int64_t mul3(int a, int b, int c)
{
    return 2 * (int64_t)mult15(a, b) * c;
}

static int64_t dot40(const int16_t *a, const int16_t *b)
{
    int64_t acc = 0;
    int n;

    for (n = 0; n < 40; n++)
        acc += a[n] * b[n];
    return 2 * acc;
}

/**
 * Three-tap predictor (Q11) of cur[0..39] from the signal at distance lag: the
 * least-squares solution,
 * by Cramer's rule on normalised correlations. w[0..2] are the correlations of
 * cur with the three taps'
 * inputs, scaled by 2^shift.
 */
static void pitch_taps(const int16_t *cur, int lag, int16_t taps[3],
                       int16_t w[9], int *shift)
{
    const int16_t *p = cur + lag;
    const int16_t *x[9] = { cur, cur, cur, p - 1, p, p + 1, p - 1, p, p - 1 };
    const int16_t *y[9] = { p - 1, p, p + 1, p - 1, p, p + 1, p, p + 1, p + 1 };
    int32_t c[9];
    int64_t m = 0, det, num[3];
    int k, d;

    for (k = 0; k < 9; k++) {
        int64_t a;
        c[k] = sat32(dot40(x[k], y[k]));
        a = c[k] < 0 ? -(int64_t)c[k] : c[k];
        if (a > m)
            m = a;
    }
    *shift = norm_shift(sat32(m));
    for (k = 0; k < 9; k++)
        w[k] = sat32(shift64(c[k], *shift)) >> 16;

    det = mul3(w[4], w[3], w[5]) + 2 * mul3(w[7], w[6], w[8]) -
          mul3(w[8], w[4], w[8]) - mul3(w[7], w[3], w[7]) - mul3(w[5], w[6], w[6]);
    d = round16(det);
    num[0] = mul3(w[0], w[4], w[5]) + mul3(w[7], w[6], w[2]) + mul3(w[8], w[1], w[7]) -
             mul3(w[8], w[4], w[2]) - mul3(w[0], w[7], w[7]) - mul3(w[1], w[6], w[5]);
    num[1] = mul3(w[1], w[3], w[5]) + mul3(w[0], w[7], w[8]) + mul3(w[8], w[6], w[2]) -
             mul3(w[8], w[1], w[8]) - mul3(w[7], w[3], w[2]) - mul3(w[0], w[6], w[5]);
    num[2] = mul3(w[4], w[3], w[2]) + mul3(w[1], w[6], w[8]) + mul3(w[0], w[6], w[7]) -
             mul3(w[0], w[4], w[8]) - mul3(w[3], w[1], w[7]) - mul3(w[6], w[2], w[6]);
    for (k = 0; k < 3; k++) {
        int64_t n = sat32(num[k]);
        int64_t a = (n < 0 ? -n : n) >> 4;
        if (a < (int64_t)d * 65536) {
            int q = div15(a, d);
            taps[k] = n < 0 ? -q : q;
        } else {
            taps[k] = 0x7fff;
        }
    }
}

/**
 * Pitch postfilter: emphasises the periodicity of the excitation before
 * synthesis.
 * buf holds 144 samples of history and the 160 samples of the frame, which are
 * modified.
 */
static void pitch_postfilter(int16_t *buf, const TRCFrame *f, int type,
                             int nsub)
{
    int16_t scaled[304], taps[4][3] = { { 0 } }, lags[4] = { 0 };
    int64_t m = 0;
    int i, n, k, shift;

    /* work on a copy scaled to about 12 bits */
    for (n = 0; n < 304; n++) {
        int64_t a = (int64_t)(buf[n] < 0 ? -buf[n] : buf[n]) << 16;
        if (a >= m)
            m = a;
        m |= a;
    }
    shift = norm_shift((int64_t)(sat32(m) >> 16) * 65536);
    for (n = 0; n < 304; n++)
        scaled[n] = (buf[n] * (1 << (shift + 1))) >> 4;

    for (i = 0; i < 4; i++) {
        const int16_t *cur = scaled + 144 + 40 * i;
        int16_t tb[3] = { 0 }, tf[3] = { 0 }, wb[9], wf[9];
        int lag = f->sub[nsub == 4 ? i : i / 2].lag;
        int lo = lag - 2, hi = lag + 2, back = 0, fwd = 0, sb = 0, sf = 0, l;
        int64_t best = 0, c;

        if (hi > 143) {
            hi = 143;
            lo = 139;
        }
        for (l = lo; l <= hi; l++) {
            c = dot40(cur, cur - l);
            if (c > best) {
                best = c;
                back = -l;
            }
        }
        best = 0;
        if (144 + 40 * i + hi + 40 < 304)
            for (l = lo; l <= hi; l++) {
                c = dot40(cur, cur + l);
                if (c > best) {
                    best = c;
                    fwd  = l;
                }
            }
        if (back)
            pitch_taps(cur, back, tb, wb, &sb);
        if (fwd)
            pitch_taps(cur, fwd, tf, wf, &sf);
        if (back && fwd) {
            int64_t gb = 0, gf = 0;
            for (k = 0; k < 3; k++) {
                gb += 2 * wb[k] * tb[k];
                gf += 2 * wf[k] * tf[k];
            }
            if (shift64(gf, -sf) < shift64(gb, -sb))
                fwd = 0;
            else
                back = 0;
        }
        if (back) {
            memcpy(taps[i], tb, sizeof(tb));
            lags[i] = back;
        } else if (fwd) {
            memcpy(taps[i], tf, sizeof(tf));
            lags[i] = fwd;
        }
    }

    memcpy(scaled, buf, sizeof(scaled));    /* the unmodified excitation */
    for (i = 0; i < 4; i++) {
        const int16_t *cur = scaled + 144 + 40 * i, *p = cur + lags[i];
        int16_t pred[40];
        int64_t ec = 0, ep = 0, cc = 0;
        int en[3], den, sc, w;

        if (!lags[i])
            continue;
        for (n = 0; n < 40; n++) {
            pred[n] = round16((2 * ((int64_t)taps[i][0] * p[n - 1] +
                                    taps[i][1] * p[n] +
                                    taps[i][2] * p[n + 1])) * 16);
            ec += cur[n] * cur[n];
            ep += pred[n] * pred[n];
            cc += cur[n] * pred[n];
        }
        ec = sat32((2 * ec) >> 4);
        ep = sat32((2 * ep) >> 4);
        cc = sat32((2 * cc) >> 4);
        shift = norm_shift(ec > ep ? ec : ep);
        en[0] = sat32(shift64(ec, shift)) >> 16;
        en[1] = sat32(shift64(ep, shift)) >> 16;
        en[2] = sat32(shift64(cc, shift)) >> 16;
        if ((int64_t)en[0] * en[1] >= 2 * (int64_t)en[2] * en[2])
            continue;

        w = trc_ppf_weight[type];
        for (n = 0; n < 40; n++)
            pred[n] = (pred[n] * w + 0x4000) >> 15;
        en[2] = (en[2] * w + 0x4000) >> 15;
        en[1] = (((en[1] * w + 0x4000) >> 15) * w + 0x4000) >> 15;
        den = sat32(((int64_t)en[0] * 16384 + (int64_t)en[1] * 16384 +
                     2 * ((int64_t)en[2] * 0x4000 + 0x4000)) &
                    ~(int64_t)0xffff) >> 16;
        sc = 0x7fff;
        if ((int64_t)en[0] * 16384 < (int64_t)den * 65536)
            sc = div15((int64_t)en[0] * 16384, den);
        sc = isqrt(sc << 16);
        for (n = 0; n < 40; n++)
            buf[144 + 40 * i + n] = round16(2 * (int64_t)sc * pred[n] +
                                            2 * (int64_t)sc * cur[n]);
    }
}

/* ---- comfort noise ---- */

static int16_t cng_random(uint32_t *seed)
{
    *seed = (uint32_t)((int16_t)*seed * 521 + 259);
    return (int16_t)*seed;
}

/**
 * One 40-sample subframe of noise; the gain moves 1/8 of the way to its target
 * each time.
 */
static void comfort_noise(TRCContext *c, int16_t *exc)
{
    int target = trc_fcb_gain[c->sid_gain];
    int i;

    c->cng_gain = (c->cng_gain * 57344 + target * 8192 + 0x8000) >> 16;
    for (i = 0; i < 40; i++) {
        int r = (cng_random(&c->seed) * 49152 + 0x8000) >> 16;
        exc[i] = (r * c->cng_gain + 0x4000) >> 15;
    }
}

/* ---- frames ---- */

void trc_init(TRCContext *c)
{
    memset(c, 0, sizeof(*c));
    c->pf_gain    = 0x1000;
    c->cng_gain   = trc_fcb_gain[0];
    c->prev_class = 1;
    memcpy(c->prev_lsp, trc_lsp_mean, sizeof(c->prev_lsp));
}

int trc_frame_size(uint8_t first_byte)
{
    static const int size[5] = { 11, 18, 24, 4, 2 };
    return size[frame_type(first_byte)];
}

int trc_decode_frame(TRCContext *c, const uint8_t *frame,
                     int16_t pcm[TRC_FRAME_SAMPLES])
{
    int16_t buf[144 + 160], out[10 + 160], lsp[10], lpc[10];
    TRCFrame f;
    int type = unpack_frame(frame, &f);
    int nsub = type == 0 ? 2 : 4;
    int len  = 160 / nsub;
    int16_t *exc = buf + 144;
    int limited = 0;
    int i;

    /*
     * The original decoder reads outside its buffers and tables for these
     * values.
     */
    for (i = 0; i < nsub; i++) {
        if (f.sub[i].lag > LAG_MAX) {
            f.sub[i].lag = LAG_MAX;
            limited = 1;
        }
    }
    if (f.sid_gain > SID_GAIN_MAX) {
        f.sid_gain = SID_GAIN_MAX;
        limited = 1;
    }

    if (f.cls)
        decode_lsp(f.lsp, c->prev_lsp, lsp);
    else
        memcpy(lsp, c->prev_lsp, sizeof(lsp));

    if (f.cls == 1) {
        memcpy(buf, c->exc, sizeof(c->exc));
        for (i = 0; i < nsub; i++) {
            adaptive_codebook(exc + i * len, &f.sub[i], len);
            fixed_codebook(exc + i * len, &f.sub[i], &c->fcb_gain_idx, type,
                           len);
        }
        memcpy(c->exc, buf + 160, sizeof(c->exc));
        pitch_postfilter(buf, &f, type, nsub);
    } else {
        if (f.cls == 2) {
            c->sid_gain = f.sid_gain;
            if (c->prev_class == 1) {
                c->cng_gain = trc_fcb_gain[c->sid_gain];
                c->seed     = 0x5ba0;
            }
        }
        for (i = 0; i < 4; i++)
            comfort_noise(c, exc + i * 40);
        memset(c->exc, 0, sizeof(c->exc));
    }

    memcpy(exc - 10, c->syn_mem, sizeof(c->syn_mem));
    memcpy(out, c->pf_mem, sizeof(c->pf_mem));
    for (i = 0; i < nsub; i++) {
        interpolate_lsp(lsp, c->prev_lsp, nsub, i, lpc);
        limited |= lsp_to_lpc(lpc);
        synthesis_filter(exc + i * len, lpc, len);
        postfilter(out + 10 + i * len, exc + i * len, lpc, &c->pf_gain,
                   type > 2 ? 2 : type, len);
    }

    memcpy(c->prev_lsp, lsp, sizeof(lsp));
    memcpy(c->syn_mem, exc + 150, sizeof(c->syn_mem));
    memcpy(c->pf_mem, out + 160, sizeof(c->pf_mem));
    c->prev_class = f.cls;
    memcpy(pcm, out, TRC_FRAME_SAMPLES * sizeof(*pcm));
    return limited;
}
