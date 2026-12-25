/* street12-nx (2026-12-24): the VP6 decoder's NEON (sdk/thirdparty/FFmpeg/libavcodec/aarch64/vp6dsp_aarch64.c) against
 * FFmpeg's C, on the PC through SIMDe. From the repository's root:
 *   mkdir inc; printf '#define SIMDE_ENABLE_NATIVE_ALIASES\n#include "neon.h"\n' > inc/arm_neon.h; : > inc/crtversion.h
 *   clang -O2 -DHAVE_AV_CONFIG_H -Iinc -Isdk/thirdparty/FFmpeg -Isdk/thirdparty/simde/simde/arm \
 *     -Isdk/thirdparty/simde tools/tests/vp6_neon_test.c -o vp6_neon_test && ./vp6_neon_test
 */
#include "config.h"
#undef ARCH_X86
#define ARCH_X86 0
#undef HAVE_MMX_INLINE
#define HAVE_MMX_INLINE 0
#include <stdio.h>
#include <stdlib.h>

#include "libavcodec/vp3dsp.c"
#undef M
#include "libavcodec/vp6dsp.c"
#include "libavcodec/vp6data.h"
#include "libavcodec/aarch64/vp6dsp_aarch64.c"

void av_log(void *avcl, int level, const char *fmt, ...) {}

static uint32_t seed = 1;
static uint32_t rnd(void) { return (seed = seed * 1664525u + 1013904223u) >> 8; }

static int variance_c(const uint8_t *src, ptrdiff_t stride) /* vp6.c: vp6_block_variance */
{
    int sum = 0, square_sum = 0, x, y;
    for (y = 0; y < 8; y += 2, src += 2 * stride)
        for (x = 0; x < 8; x += 2) {
            sum += src[x];
            square_sum += src[x] * src[x];
        }
    return (16 * square_sum - sum * sum) >> 8;
}

static void hv4_c(uint8_t *dst, const uint8_t *src, ptrdiff_t stride, int delta, const int16_t *w) /* vp6_filter_hv4 */
{
    int x, y;
    for (y = 0; y < 8; y++, src += stride, dst += stride)
        for (x = 0; x < 8; x++)
            dst[x] = av_clip_uint8((src[x - delta] * w[0] + src[x] * w[1] + src[x + delta] * w[2] +
                                    src[x + 2 * delta] * w[3] + 64) >> 7);
}

/* kind 1: few but very large coefficients. More of them than an 8-bit picture can give overflow the 16-bit lanes. */
enum { S = 32 };
static int fails[7];
static void check(int k, const uint8_t *a, const uint8_t *b, size_t n) { fails[k] += memcmp(a, b, n) != 0; }

int main(void)
{
    static const char *const names[7] = {"idct_put", "idct_add", "idct_dc_add", "filter_hv4", "filter_diag4", "variance", "idct10"};
    int n, i, k, bad = 0;
    for (n = 0; n < 2000000; n++) {
        uint8_t src[S * 16], a[S * 16], b[S * 16];
        int16_t ca[64] = {0}, cb[64];
        const int kind = rnd() % 4, count = kind == 0 ? 64 : 1 + rnd() % (kind == 1 ? 3 : 12), range = kind == 1 ? 8000 : kind == 2 ? 200 : 2000;
        for (i = 0; i < (int)sizeof src; i++)
            src[i] = kind == 3 ? (rnd() & 1 ? 255 : 0) : rnd();
        for (i = 0; i < count; i++)
            ca[kind == 0 ? i : rnd() % 64] = (int)(rnd() % (2 * range + 1)) - range;
        memcpy(cb, ca, sizeof ca);
        memcpy(a, src, sizeof a), memcpy(b, src, sizeof b);
        vp3_idct_put_c(a, S, ca), vp3_idct_put_neon(b, S, cb);
        check(0, a, b, sizeof a), check(0, (uint8_t *)ca, (uint8_t *)cb, sizeof ca);
        for (i = 0; i < count; i++)
            ca[kind == 0 ? i : rnd() % 64] = (int)(rnd() % (2 * range + 1)) - range;
        memcpy(cb, ca, sizeof ca);
        vp3_idct_add_c(a, S, ca), vp3_idct_add_neon(b, S, cb);
        check(1, a, b, sizeof a);
        ca[0] = cb[0] = (int)(rnd() % 16001) - 8000;
        vp3_idct_dc_add_c(a, S, ca), vp3_idct_dc_add_neon(b, S, cb);
        check(2, a, b, sizeof a);
        memset(ca, 0, sizeof ca); /* the C decoder's short IDCT: rows and columns 0 to 3 */
        for (i = 0; i < 10; i++)
            ca[(rnd() % 4) * 8 + rnd() % 4] = (int)(rnd() % 4001) - 2000;
        for (i = 0; i < 4; i++)
            for (k = 4 - i; k < 4; k++)
                ca[i * 8 + k] = 0;
        memcpy(cb, ca, sizeof ca);
        ff_vp3dsp_idct10_add(a, S, ca), vp3_idct_add_neon(b, S, cb);
        check(6, a, b, sizeof a);
        {
            const int16_t *h = vp6_block_copy_filter[rnd() % 17][rnd() % 8], *v = vp6_block_copy_filter[rnd() % 17][rnd() % 8];
            const int delta = rnd() & 1 ? 1 : S;
            memset(a, 0, sizeof a), memset(b, 0, sizeof b);
            hv4_c(a, src + 3 * S + 4, S, delta, h), ff_vp6_filter_hv4_neon(b, src + 3 * S + 4, S, delta, h);
            check(3, a, b, sizeof a);
            ff_vp6_filter_diag4_c(a, src + 3 * S + 4, S, h, v), vp6_filter_diag4_neon(b, src + 3 * S + 4, S, h, v);
            check(4, a, b, sizeof a);
        }
        fails[5] += variance_c(src, S) != ff_vp6_block_variance_neon(src, S);
    }
    for (k = 0; k < 7; k++) {
        printf("%-14s %d differences in %d\n", names[k], fails[k], n);
        bad |= fails[k];
    }
    return bad != 0;
}
