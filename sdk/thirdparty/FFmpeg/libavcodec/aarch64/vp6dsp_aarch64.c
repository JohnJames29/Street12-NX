/*
 * street12-nx (2026-12-24): NEON for the VP6 decoder (FIFA Street's 1280x720 movies on the Switch's Cortex-A57): the
 * VP3 / VP6 inverse DCT, VP6's four-tap filters and its block variance. The same results as the C versions
 * (vp3dsp.c, vp6dsp.c, vp6.c): tools/tests/vp6_neon_test.c compares them.
 *
 * This file is part of FFmpeg's build here and under FFmpeg's licence (LGPL 2.1 or later).
 */
#include <arm_neon.h>
#include <string.h>

#include "libavutil/attributes.h"
#include "libavcodec/avcodec.h"
#include "libavcodec/vp3dsp.h"
#include "libavcodec/vp56dsp.h"

/* (x * c) >> 16 for the 16-bit constants: sqdmulh is (2 * x * k) >> 16, so one more bit off is the exact floor. The
 * constants over 32767 are taken less 65536 and x added back. */
#define MUL_LO(x, c) vshrq_n_s16(vqdmulhq_n_s16(x, (int16_t)(c)), 1)
#define MUL_HI(x, c) vaddq_s16(vshrq_n_s16(vqdmulhq_n_s16(x, (int16_t)((c) - 65536)), 1), x)

static av_always_inline void idct_1d(int16x8_t v[8], int16x8_t bias)
{
    const int16x8_t A = vaddq_s16(MUL_HI(v[1], 64277), MUL_LO(v[7], 12785));
    const int16x8_t B = vsubq_s16(MUL_LO(v[1], 12785), MUL_HI(v[7], 64277));
    const int16x8_t C = vaddq_s16(MUL_HI(v[3], 54491), MUL_HI(v[5], 36410));
    const int16x8_t D = vsubq_s16(MUL_HI(v[5], 54491), MUL_HI(v[3], 36410));
    const int16x8_t ac = vsubq_s16(A, C), bd = vsubq_s16(B, D);
    const int16x8_t Ad = MUL_HI(ac, 46341), Bd = MUL_HI(bd, 46341);
    const int16x8_t Cd = vaddq_s16(A, C), Dd = vaddq_s16(B, D);
    const int16x8_t s04 = vaddq_s16(v[0], v[4]), d04 = vsubq_s16(v[0], v[4]);
    const int16x8_t E = vaddq_s16(MUL_HI(s04, 46341), bias), F = vaddq_s16(MUL_HI(d04, 46341), bias);
    const int16x8_t G = vaddq_s16(MUL_HI(v[2], 60547), MUL_LO(v[6], 25080));
    const int16x8_t H = vsubq_s16(MUL_LO(v[2], 25080), MUL_HI(v[6], 60547));
    const int16x8_t Ed = vsubq_s16(E, G), Gd = vaddq_s16(E, G);
    const int16x8_t Add = vaddq_s16(F, Ad), Bdd = vsubq_s16(Bd, H);
    const int16x8_t Fd = vsubq_s16(F, Ad), Hd = vaddq_s16(Bd, H);

    v[0] = vaddq_s16(Gd, Cd);
    v[7] = vsubq_s16(Gd, Cd);
    v[1] = vaddq_s16(Add, Hd);
    v[2] = vsubq_s16(Add, Hd);
    v[3] = vaddq_s16(Ed, Dd);
    v[4] = vsubq_s16(Ed, Dd);
    v[5] = vaddq_s16(Fd, Bdd);
    v[6] = vsubq_s16(Fd, Bdd);
}

static av_always_inline void transpose8(int16x8_t v[8])
{
    const int16x8_t a0 = vtrn1q_s16(v[0], v[1]), a1 = vtrn2q_s16(v[0], v[1]);
    const int16x8_t a2 = vtrn1q_s16(v[2], v[3]), a3 = vtrn2q_s16(v[2], v[3]);
    const int16x8_t a4 = vtrn1q_s16(v[4], v[5]), a5 = vtrn2q_s16(v[4], v[5]);
    const int16x8_t a6 = vtrn1q_s16(v[6], v[7]), a7 = vtrn2q_s16(v[6], v[7]);
#define T32(n, a, b) vreinterpretq_s64_s32(vtrn##n##q_s32(vreinterpretq_s32_s16(a), vreinterpretq_s32_s16(b)))
    const int64x2_t b0 = T32(1, a0, a2), b2 = T32(2, a0, a2), b1 = T32(1, a1, a3), b3 = T32(2, a1, a3);
    const int64x2_t b4 = T32(1, a4, a6), b6 = T32(2, a4, a6), b5 = T32(1, a5, a7), b7 = T32(2, a5, a7);
#undef T32
    v[0] = vreinterpretq_s16_s64(vtrn1q_s64(b0, b4));
    v[1] = vreinterpretq_s16_s64(vtrn1q_s64(b1, b5));
    v[2] = vreinterpretq_s16_s64(vtrn1q_s64(b2, b6));
    v[3] = vreinterpretq_s16_s64(vtrn1q_s64(b3, b7));
    v[4] = vreinterpretq_s16_s64(vtrn2q_s64(b0, b4));
    v[5] = vreinterpretq_s16_s64(vtrn2q_s64(b1, b5));
    v[6] = vreinterpretq_s16_s64(vtrn2q_s64(b2, b6));
    v[7] = vreinterpretq_s16_s64(vtrn2q_s64(b3, b7));
}

static av_always_inline void idct_2d(int16x8_t v[8], int16_t *block, int bias)
{
    int i;
    for (i = 0; i < 8; i++)
        v[i] = vld1q_s16(block + 8 * i);
    idct_1d(v, vdupq_n_s16(0));
    transpose8(v);
    idct_1d(v, vdupq_n_s16(bias));
    memset(block, 0, 64 * sizeof(*block));
}

static void vp3_idct_put_neon(uint8_t *dest, ptrdiff_t stride, int16_t *block)
{
    int16x8_t v[8];
    int i;
    idct_2d(v, block, 8 + 16 * 128);
    for (i = 0; i < 8; i++, dest += stride)
        vst1_u8(dest, vqshrun_n_s16(v[i], 4));
}

static void vp3_idct_add_neon(uint8_t *dest, ptrdiff_t stride, int16_t *block)
{
    int16x8_t v[8];
    int i;
    idct_2d(v, block, 8);
    for (i = 0; i < 8; i++, dest += stride) {
        const int16x8_t d = vreinterpretq_s16_u16(vmovl_u8(vld1_u8(dest)));
        vst1_u8(dest, vqmovun_s16(vsraq_n_s16(d, v[i], 4)));
    }
}

static void vp3_idct_dc_add_neon(uint8_t *dest, ptrdiff_t stride, int16_t *block)
{
    const int16x8_t dc = vdupq_n_s16((block[0] + 15) >> 5);
    int i;
    block[0] = 0;
    for (i = 0; i < 8; i++, dest += stride)
        vst1_u8(dest, vqmovun_s16(vreinterpretq_s16_u16(vaddw_u8(vreinterpretq_u16_s16(dc), vld1_u8(dest)))));
}

/* VP6's filters (vp6_block_copy_filter): the outer two weights are never positive, the inner two never negative. The
 * inner sum fits 16 unsigned bits; what a saturating subtraction clamps to 0 is what the C version clips to 0. */
static av_always_inline uint8x8_t filter4(uint8x8_t a, uint8x8_t b, uint8x8_t c, uint8x8_t d, const uint8x8_t w[4])
{
    const uint16x8_t in = vmlal_u8(vmull_u8(b, w[1]), c, w[2]);
    const uint16x8_t out = vmlal_u8(vmull_u8(a, w[0]), d, w[3]);
    return vqrshrn_n_u16(vqsubq_u16(in, out), 7);
}

static av_always_inline void weights4(uint8x8_t w[4], const int16_t *weights)
{
    w[0] = vdup_n_u8(-weights[0]);
    w[1] = vdup_n_u8(weights[1]);
    w[2] = vdup_n_u8(weights[2]);
    w[3] = vdup_n_u8(-weights[3]);
}

void ff_vp6_filter_hv4_neon(uint8_t *dst, const uint8_t *src, ptrdiff_t stride, int delta, const int16_t *weights)
{
    uint8x8_t w[4];
    int y;
    weights4(w, weights);
    for (y = 0; y < 8; y++, src += stride, dst += stride)
        vst1_u8(dst, filter4(vld1_u8(src - delta), vld1_u8(src), vld1_u8(src + delta), vld1_u8(src + 2 * delta), w));
}

static void vp6_filter_diag4_neon(uint8_t *dst, uint8_t *src, ptrdiff_t stride, const int16_t *h_weights,
                                  const int16_t *v_weights)
{
    uint8x8_t w[4], t[11];
    int y;
    weights4(w, h_weights);
    src -= stride;
    for (y = 0; y < 11; y++, src += stride)
        t[y] = filter4(vld1_u8(src - 1), vld1_u8(src), vld1_u8(src + 1), vld1_u8(src + 2), w);
    weights4(w, v_weights);
    for (y = 0; y < 8; y++, dst += stride)
        vst1_u8(dst, filter4(t[y], t[y + 1], t[y + 2], t[y + 3], w));
}

int ff_vp6_block_variance_neon(const uint8_t *src, ptrdiff_t stride)
{
    const uint8x8_t r0 = vld1_u8(src), r1 = vld1_u8(src + 2 * stride);
    const uint8x8_t r2 = vld1_u8(src + 4 * stride), r3 = vld1_u8(src + 6 * stride);
    const uint8x8_t a = vuzp1_u8(r0, r1), b = vuzp1_u8(r2, r3);
    const int sum = vaddlvq_u8(vcombine_u8(a, b));
    const int square_sum = vaddvq_u32(vpadalq_u16(vpaddlq_u16(vmull_u8(a, a)), vmull_u8(b, b)));
    return (16 * square_sum - sum * sum) >> 8;
}

av_cold void ff_vp6dsp_init_aarch64(VP56DSPContext *s)
{
    s->vp6_filter_diag4 = vp6_filter_diag4_neon;
}

av_cold void ff_vp3dsp_init_aarch64(VP3DSPContext *c, int flags)
{
    c->idct_put    = vp3_idct_put_neon;
    c->idct_add    = vp3_idct_add_neon;
    c->idct_dc_add = vp3_idct_dc_add_neon;
}
