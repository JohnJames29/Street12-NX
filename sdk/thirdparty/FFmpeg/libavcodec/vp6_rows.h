/*
 * street12-nx (2026-12-24): VP6 pictures in two halves, for FIFA Street's 1280x720 movies on the Switch's 1 GHz cores.
 * Included by vp56.c (it uses its static functions).
 *
 * vp6_parse_row reads a macroblock row's types, vectors and coefficients from the bitstream (each bool depends on the
 * one before: one thread) into VP6RowMB records; vp6_render_row makes the row's pixels from them. A row's pixels need
 * only the previous and the golden picture (VP6 has no prediction from the picture's own pixels and no loop filter
 * after it), so any thread can render any parsed row: the parsing thread's helper (ff_vp6_threads) starts with the
 * first, and the parsing thread renders what is left when it is done. Without a helper it does all of it.
 *
 * The game's movies all have Huffman-coded coefficients. FFmpeg makes 40 tables of 4 KB a picture for them; here a
 * table is 256 bytes and is made only when its probabilities have changed, and a coefficient's code, extra bits and
 * sign come from one 64-bit window. The types and vectors (arithmetic-coded bools) are read through such a window too.
 * The coefficients are kept as (position, value) pairs: the zero ones, most of them, are never touched. The same
 * pictures as ff_vp56_decode_mbs, which stays for what this does not do (rows_can in vp6.c): tools/tests/vp6_bench.cpp.
 *
 * This file is part of FFmpeg's build here and under FFmpeg's licence (LGPL 2.1 or later).
 */
#include "libavutil/intreadwrite.h"
#include "vp6data.h"

FFVp6Threads ff_vp6_threads;

/* ---- bools ---- */

typedef struct VP6Bools {
    uint64_t value;     /* the next bits, the first at the top */
    const uint8_t *buffer, *end;
    int count;          /* the bits in value after the first 8; under 0: refill before the next bool */
    unsigned range;     /* 128..255 */
} VP6Bools;

#define VP6_PADDING 0x40000000 /* added to count at the data's end: zeros follow */

static av_noinline void vp6_bools_refill_end(VP6Bools *c)
{
    int shift = 48 - c->count;
    while (shift >= 0 && c->buffer < c->end) {
        c->value |= (uint64_t)*c->buffer++ << shift;
        c->count += 8;
        shift -= 8;
    }
    if (c->buffer == c->end && c->count < VP6_PADDING / 2)
        c->count += VP6_PADDING;
}

static av_always_inline void vp6_bools_refill(VP6Bools *c)
{
    if (c->end - c->buffer >= 8) {
        const int shift = 48 - c->count, bits = (shift & ~7) + 8; /* shift: 48..55 */
        c->value |= AV_RB64(c->buffer) >> (64 - bits) << (shift & 7);
        c->count += bits;
        c->buffer += bits >> 3;
    } else {
        VP6Bools t = *c; /* a copy: c's own address is not taken, it stays in registers */
        vp6_bools_refill_end(&t);
        *c = t;
    }
}

static av_always_inline int vp6_bool(VP6Bools *c, unsigned prob)
{
    const unsigned low = 1 + (((c->range - 1) * prob) >> 8);
    const uint64_t low_shift = (uint64_t)low << 56;
    unsigned range;
    int bit, shift;

    if (__builtin_expect(c->count < 0, 0))
        vp6_bools_refill(c);
    bit = c->value >= low_shift;
    range = bit ? c->range - low : low;
    c->value = bit ? c->value - low_shift : c->value;
    shift = __builtin_clz(range) - 24;
    c->range = range << shift;
    c->value <<= shift;
    c->count -= shift;
    return bit;
}

static av_always_inline int vp6_tree(VP6Bools *c, const VP56Tree *tree, const uint8_t *probs)
{
    while (tree->val > 0)
        tree += vp6_bool(c, probs[tree->prob_idx]) ? tree->val : 1;
    return -tree->val;
}

/* FFmpeg's state (24-bit window, normalised at the next bool) as this one's. */
static void vp6_bools_from(VP6Bools *d, const VP56RangeCoder *c)
{
    const int shift = ff_vp56_norm_shift[c->high];
    d->value  = (uint64_t)c->code_word << 40 << shift;
    d->count  = -c->bits - shift;
    d->range  = c->high << shift;
    d->buffer = c->buffer;
    d->end    = c->end;
    if (d->buffer > d->end)
        d->buffer = d->end;
}

/* ---- Huffman codes ---- */

typedef struct VP6Bits {
    uint64_t value;     /* the next bits, the first at the top */
    const uint8_t *buffer, *end;
    int count;          /* the bits in value */
} VP6Bits;

/* At least 56 bits: a coefficient takes 23 at most, a run 14, a count of empty blocks 9. */
static av_always_inline void vp6_bits_refill(VP6Bits *g)
{
    if (g->buffer < g->end) /* the packet's padding is longer than the 7 bytes read past its end */
        g->value |= AV_RB64(g->buffer) >> g->count;
    g->buffer += (63 - g->count) >> 3;
    g->count |= 56;
}

static av_always_inline unsigned vp6_bits(VP6Bits *g, int n) /* n: 1.. */
{
    const unsigned v = g->value >> (64 - n);
    g->value <<= n;
    g->count -= n;
    return v;
}

#define VP6_CODE_BITS 7
#define VP6_LONG 0x80

typedef struct VP6Codes {
    uint8_t model[11];
    uint8_t made;
    uint8_t child[24];                 /* a node's first child, the second follows; a symbol: 0x80 | it */
    uint8_t code[1 << VP6_CODE_BITS][2]; /* the code's length and its symbol, or VP6_LONG and the node after these bits */
} VP6Codes;

static void vp6_codes_fill(VP6Codes *t, int node, unsigned prefix, int length)
{
    const int c = t->child[node];
    if ((c & 0x80) || length == VP6_CODE_BITS) {
        const int n = 1 << (VP6_CODE_BITS - length);
        int i;
        for (i = 0; i < n; i++) {
            t->code[(prefix << (VP6_CODE_BITS - length)) + i][0] = c & 0x80 ? length : VP6_LONG;
            t->code[(prefix << (VP6_CODE_BITS - length)) + i][1] = c & 0x80 ? c & 0x7F : node;
        }
        return;
    }
    vp6_codes_fill(t, c,     prefix << 1,     length + 1);
    vp6_codes_fill(t, c + 1, prefix << 1 | 1, length + 1);
}

/* vp6_build_huff_tree and ff_huff_build_tree (with FF_HUFFMAN_FLAG_HNODE_FIRST) for size (9 or 12) symbols. */
static void vp6_codes_make(VP6Codes *t, const uint8_t *model, const uint8_t *map, int size)
{
    int p[24], count[24], i, j, nodes = size;

    if (t->made && !memcmp(t->model, model, size - 1))
        return;
    memcpy(t->model, model, size - 1);
    t->made = 1;

    p[size] = 256;
    for (i = 0; i < size - 1; i++) {
        const int a = p[size + i] * model[i] >> 8, b = p[size + i] * (255 - model[i]) >> 8;
        p[map[2 * i]]     = a + !a;
        p[map[2 * i + 1]] = b + !b;
    }
    for (i = 0; i < size; i++) { /* by count, the last symbol first among equals */
        for (j = i; j > 0 && count[j - 1] >= p[i]; j--) {
            count[j] = count[j - 1];
            t->child[j] = t->child[j - 1];
        }
        count[j] = p[i];
        t->child[j] = 0x80 | i;
    }
    for (i = 0; i < 2 * size - 2; i += 2) {
        const int sum = count[i] + count[i + 1];
        for (j = nodes; j > i + 2 && sum <= count[j - 1]; j--) {
            count[j] = count[j - 1];
            t->child[j] = t->child[j - 1];
        }
        count[j] = sum;
        t->child[j] = i;
        nodes++;
    }
    vp6_codes_fill(t, 2 * size - 2, 0, 0);
}

static av_always_inline int vp6_code(VP6Bits *g, const VP6Codes *t)
{
    const uint8_t *const e = t->code[g->value >> (64 - VP6_CODE_BITS)];
    int node, length = e[0];
    if (__builtin_expect(length != VP6_LONG, 1)) {
        g->value <<= length;
        g->count -= length;
        return e[1];
    }
    g->value <<= VP6_CODE_BITS;
    g->count -= VP6_CODE_BITS;
    node = e[1];
    do
        node = t->child[node] + vp6_bits(g, 1);
    while (!(t->child[node] & 0x80));
    return t->child[node] & 0x7F;
}

/* ---- a row's records ---- */

typedef struct VP6RowMB {
    VP56mv mv[6];
    int16_t dc[6];      /* predicted and dequantised */
    uint8_t n[6];       /* the pairs of the block's other coefficients */
    uint8_t selector[6];
    uint8_t type;
} VP6RowMB;

#define VP6_CHUNK (1 << 16) /* pairs; a row has at most 120 * 6 * 63 */
#define VP6_MAX_WIDTH 120

typedef struct VP6Rows {
    VP56Context *s;
    VP56Context *render[2]; /* the parsing thread's and its helper's: a copy of s, with its own edge buffer */
    uint8_t *edge[2];
    int edge_size;
    DECLARE_ALIGNED(16, int16_t, block)[2][64]; /* all zero between blocks */
    VP6RowMB *mbs;
    uint32_t **row_pairs;   /* each row's first pair: position | value << 16 */
    int mb_width, mb_height;
    uint32_t **chunks;
    int nb_chunks, chunk;
    unsigned used;
    VP6Codes dccv[2], runv[2], ract[2][3][4];
    unsigned nb_null[2][2]; /* the blocks to come without a DC / without the others, by plane type */
    int failed;
    int parsed, next;       /* rows (atomic) */
} VP6Rows;

static av_cold void vp6_rows_free(VP56Context *s)
{
    VP6Rows *r = s->rows;
    int i;
    if (!r)
        return;
    for (i = 0; i < 2; i++) {
        av_freep(&r->render[i]);
        av_freep(&r->edge[i]);
    }
    for (i = 0; i < r->nb_chunks; i++)
        av_freep(&r->chunks[i]);
    av_freep(&r->chunks);
    av_freep(&r->mbs);
    av_freep(&r->row_pairs);
    av_freep(&s->rows);
}

static VP6Rows *vp6_rows_get(VP56Context *s)
{
    const int edge_size = 16 * FFABS(s->frames[VP56_FRAME_CURRENT]->linesize[0]);
    VP6Rows *r = s->rows;
    int i;

    if (r && (r->mb_width != s->mb_width || r->mb_height != s->mb_height || r->edge_size < edge_size)) {
        vp6_rows_free(s);
        r = NULL;
    }
    if (!r) {
        if (s->mb_width > VP6_MAX_WIDTH || !(r = s->rows = av_mallocz(sizeof(*r))))
            return NULL;
        r->s = s;
        r->mb_width = s->mb_width;
        r->mb_height = s->mb_height;
        r->edge_size = edge_size;
        r->mbs = av_malloc_array(s->mb_width * s->mb_height, sizeof(*r->mbs));
        r->row_pairs = av_malloc_array(s->mb_height, sizeof(*r->row_pairs));
        r->chunks = av_mallocz_array(s->mb_height, sizeof(*r->chunks));
        for (i = 0; i < 2; i++) {
            r->render[i] = av_malloc(sizeof(*s));
            r->edge[i] = av_malloc(edge_size);
        }
        if (!r->mbs || !r->row_pairs || !r->chunks || !r->render[0] || !r->render[1] || !r->edge[0] || !r->edge[1]) {
            vp6_rows_free(s);
            return NULL;
        }
    }
    return r;
}

/* ---- parsing ---- */

static void vp6_row_adjust_vector(VP56Context *s, VP6Bools *c, VP56mv *vect)
{
    const VP56Model *model = s->modelp;
    int comp, i;

    *vect = s->vector_candidate_pos < 2 ? s->vector_candidate[0] : (VP56mv) {0, 0};
    for (comp = 0; comp < 2; comp++) {
        int delta = 0;
        if (vp6_bool(c, model->vector_dct[comp])) {
            static const uint8_t prob_order[] = {0, 1, 2, 7, 6, 5, 4};
            for (i = 0; i < sizeof(prob_order); i++) {
                const int j = prob_order[i];
                delta |= vp6_bool(c, model->vector_fdv[comp][j]) << j;
            }
            if (delta & 0xF0)
                delta |= vp6_bool(c, model->vector_fdv[comp][3]) << 3;
            else
                delta |= 8;
        } else {
            delta = vp6_tree(c, ff_vp56_pva_tree, model->vector_pdv[comp]);
        }
        if (delta && vp6_bool(c, model->vector_sig[comp]))
            delta = -delta;
        if (!comp)
            vect->x += delta;
        else
            vect->y += delta;
    }
}

/* vp56_decode_mv and vp56_decode_4mv */
static void vp6_row_vectors(VP56Context *s, VP6Bools *bools, VP6RowMB *mb, int row, int col)
{
    VP56Macroblock *const here = &s->macroblocks[row * s->mb_width + col];
    VP56mv mv = {0, 0};
    VP6Bools c = *bools;
    const uint8_t *model;
    int b, ctx;

    ctx = vp56_get_vectors_predictors(s, row, col, VP56_FRAME_PREVIOUS);
    model = s->modelp->mb_type[ctx][s->mb_type];
    if (!vp6_bool(&c, model[0]))
        s->mb_type = vp6_tree(&c, ff_vp56_pmbt_tree, model);
    here->type = mb->type = s->mb_type;

    switch (s->mb_type) {
    case VP56_MB_INTER_V1_PF:
        mv = s->vector_candidate[0];
        break;
    case VP56_MB_INTER_V2_PF:
        mv = s->vector_candidate[1];
        break;
    case VP56_MB_INTER_V1_GF:
        vp56_get_vectors_predictors(s, row, col, VP56_FRAME_GOLDEN);
        mv = s->vector_candidate[0];
        break;
    case VP56_MB_INTER_V2_GF:
        vp56_get_vectors_predictors(s, row, col, VP56_FRAME_GOLDEN);
        mv = s->vector_candidate[1];
        break;
    case VP56_MB_INTER_DELTA_GF:
        vp56_get_vectors_predictors(s, row, col, VP56_FRAME_GOLDEN);
    case VP56_MB_INTER_DELTA_PF:
        vp6_row_adjust_vector(s, &c, &mv);
        break;
    case VP56_MB_INTER_4V: {
        int type[4], x = 0, y = 0;
        for (b = 0; b < 4; b++) {
            type[b] = vp6_bool(&c, 128) << 1;
            type[b] |= vp6_bool(&c, 128);
        }
        for (b = 0; b < 4; b++) {
            VP56mv v = {0, 0};
            if (type[b] == 1)
                vp6_row_adjust_vector(s, &c, &v);
            else if (type[b])
                v = s->vector_candidate[type[b] - 2];
            mb->mv[b] = v;
            x = (int16_t)(x + v.x);
            y = (int16_t)(y + v.y);
        }
        here->mv = mb->mv[3];
        mb->mv[4].x = mb->mv[5].x = RSHIFT(x, 2);
        mb->mv[4].y = mb->mv[5].y = RSHIFT(y, 2);
        *bools = c;
        return;
    }
    default:
        break;
    }
    here->mv = mv;
    for (b = 0; b < 6; b++)
        mb->mv[b] = mv;
    *bools = c;
}

/* vp6_get_nb_null */
static av_always_inline unsigned vp6_row_nb_null(VP6Bits *g)
{
    unsigned v = vp6_bits(g, 2);
    if (v == 2) {
        v += vp6_bits(g, 2);
    } else if (v == 3) {
        v = vp6_bits(g, 1) << 2;
        v = 6 + v + vp6_bits(g, 2 + v);
    }
    return v;
}

/* vp6_parse_coeff_huffman and vp56_add_predictors_dc; returns the end of the macroblock's pairs. */
static uint32_t *vp6_row_coefficients(VP6Rows *r, VP6Bits *bits, VP6RowMB *mb, uint32_t *pair)
{
    VP56Context *const s = r->s;
    const VP56Model *const model = s->modelp;
    const uint8_t *const permute = s->idct_scantable;
    const int dequant_ac = s->dequant_ac, dequant_dc = s->dequant_dc;
    const VP56Frame ref_frame = ff_vp56_reference_frame[mb->type];
    VP6Bits g = *bits;
    int b;

    for (b = 0; b < 6; b++) {
        VP56RefDc *const above = &s->above_blocks[s->above_block_idx[b]], *const left = &s->left_block[ff_vp56_b6to4[b]];
        int16_t *const prev_dc = &s->prev_dc[ff_vp56_b2p[b]][ref_frame];
        const int pt = b > 3;
        uint32_t *const first = pair;
        const VP6Codes *codes = &r->dccv[pt];
        int coeff_idx = 0, dc = 0, count = 0, predicted = 0;

        for (;;) {
            int run = 1, ct = 0;
            if (coeff_idx < 2 && r->nb_null[coeff_idx][pt]) {
                r->nb_null[coeff_idx][pt]--;
                if (coeff_idx)
                    break;
            } else {
                int coeff;
                vp6_bits_refill(&g);
                coeff = vp6_code(&g, codes);
                if (coeff == 0) {
                    if (coeff_idx) {
                        run += vp6_code(&g, &r->runv[coeff_idx >= 6]);
                        if (run >= 9)
                            run += vp6_bits(&g, 6);
                    } else {
                        r->nb_null[0][pt] = vp6_row_nb_null(&g);
                    }
                } else if (coeff == 11) { /* the block's end */
                    if (coeff_idx == 1)
                        r->nb_null[1][pt] = vp6_row_nb_null(&g);
                    break;
                } else {
                    int v = ff_vp56_coeff_bias[coeff], sign;
                    if (coeff > 4)
                        v += vp6_bits(&g, coeff <= 9 ? coeff - 4 : 11);
                    ct = 1 + (v > 1);
                    sign = vp6_bits(&g, 1);
                    v = (v ^ -sign) + sign;
                    if (coeff_idx)
                        *pair++ = permute[model->coeff_index_to_pos[coeff_idx]] | (uint32_t)(v * dequant_ac) << 16;
                    else
                        dc = v;
                }
            }
            coeff_idx += run;
            if (coeff_idx >= 64)
                break;
            codes = &r->ract[pt][ct][FFMIN(vp6_coeff_groups[coeff_idx], 3)];
        }

        mb->n[b] = pair - first;
        mb->selector[b] = model->coeff_index_to_idct_selector[FFMIN(coeff_idx, 63)];

        if (ref_frame == left->ref_frame) {
            predicted += left->dc_coeff;
            count++;
        }
        if (ref_frame == above->ref_frame) {
            predicted += above->dc_coeff;
            count++;
        }
        if (count == 0)
            predicted = *prev_dc;
        else if (count == 2)
            predicted /= 2;
        dc = (int16_t)(dc + predicted);
        *prev_dc = above->dc_coeff = left->dc_coeff = dc;
        above->ref_frame = left->ref_frame = ref_frame;
        mb->dc[b] = dc * dequant_dc;
    }
    *bits = g;
    return pair;
}

/* One row; under 0 when the data ended before it. */
static int vp6_parse_row(VP6Rows *r, VP6Bools *modes, VP6Bits *coeffs, int row)
{
    VP56Context *const s = r->s;
    const int key = s->frames[VP56_FRAME_CURRENT]->key_frame;
    VP6RowMB *mb = r->mbs + row * r->mb_width;
    uint32_t *pair;
    int col, b;

    if (!r->chunks[r->chunk] || VP6_CHUNK - r->used < r->mb_width * 6 * 63) {
        if (r->chunks[r->chunk])
            r->chunk++;
        r->used = 0;
        if (!r->chunks[r->chunk]) {
            if (!(r->chunks[r->chunk] = av_malloc_array(VP6_CHUNK, sizeof(uint32_t))))
                return AVERROR(ENOMEM);
            r->nb_chunks = r->chunk + 1;
        }
    }
    pair = r->row_pairs[row] = r->chunks[r->chunk] + r->used;

    for (b = 0; b < 4; b++) {
        s->left_block[b].ref_frame = VP56_FRAME_NONE;
        s->left_block[b].dc_coeff = 0;
        s->left_block[b].not_null_dc = 0;
    }
    s->above_block_idx[0] = s->above_block_idx[2] = 1;
    s->above_block_idx[1] = s->above_block_idx[3] = 2;
    s->above_block_idx[4] = 2 * s->mb_width + 2 + 1;
    s->above_block_idx[5] = 3 * s->mb_width + 4 + 1;

    for (col = 0; col < r->mb_width; col++, mb++) {
        if (key)
            mb->type = VP56_MB_INTRA;
        else
            vp6_row_vectors(s, modes, mb, row, col);
        pair = vp6_row_coefficients(r, coeffs, mb, pair);
        for (b = 0; b < 4; b++)
            s->above_block_idx[b] += 2;
        s->above_block_idx[4]++;
        s->above_block_idx[5]++;
    }
    r->used = pair - r->chunks[r->chunk];
    if ((coeffs->buffer - coeffs->end) * 8 > coeffs->count) {
        av_log(s->avctx, AV_LOG_ERROR, "vp6_parse_row: the picture's data ended before its rows\n");
        return AVERROR_INVALIDDATA;
    }
    return 0;
}

/* ---- rendering ---- */

/* What the inverse DCT makes of a DC alone, before the prediction. */
static av_always_inline int vp6_dc_only(int dc)
{
    return ((((dc * 46341) >> 16) * 46341 >> 16) + 8) >> 4;
}

static av_always_inline const uint32_t *vp6_render_block(VP56Context *s, const VP6RowMB *mb, int b, uint8_t *dst,
                                                         ptrdiff_t stride, int16_t *block, const uint32_t *pair)
{
    const uint32_t *const end = pair + mb->n[b];

    if (pair == end) {
        if (mb->type == VP56_MB_INTRA) {
            const int v = av_clip_uint8(vp6_dc_only(mb->dc[b]) + 128);
            int y;
            for (y = 0; y < 8; y++, dst += stride)
                memset(dst, v, 8);
        } else if (mb->dc[b]) {
            /* idct_dc_add adds (block[0] + 15) >> 5: the full transform's sum where that is what the block has */
            block[0] = mb->selector[b] > 1 ? av_clip(vp6_dc_only(mb->dc[b]), -1000, 1000) * 32 : mb->dc[b];
            s->vp3dsp.idct_dc_add(dst, stride, block);
        }
        return end;
    }
    for (; pair != end; pair++)
        block[*pair & 63] = (int16_t)(*pair >> 16);
    block[0] = mb->dc[b];
    if (mb->type == VP56_MB_INTRA)
        vp56_idct_put(s, dst, stride, block, mb->selector[b]);
    else
        vp56_idct_add(s, dst, stride, block, mb->selector[b]);
    return end;
}

static void vp6_render_row(VP6Rows *r, int who, int row)
{
    VP56Context *const s = r->render[who];
    int16_t *const block = r->block[who];
    AVFrame *const current = s->frames[VP56_FRAME_CURRENT];
    const ptrdiff_t stride = s->stride[0], stride_uv = s->stride[1];
    const VP6RowMB *mb = r->mbs + row * r->mb_width;
    const uint32_t *pair = r->row_pairs[row];
    int col, b;

    for (col = 0; col < r->mb_width; col++, mb++) {
        const AVFrame *const ref = s->frames[ff_vp56_reference_frame[mb->type]];
        const int y0 = row * 16 * stride + col * 16, uv0 = row * 8 * stride_uv + col * 8;
        uint8_t *const luma = current->data[0] + y0;

        s->block_offset[0] = y0;
        s->block_offset[1] = y0 + 8;
        s->block_offset[2] = y0 + 8 * stride;
        s->block_offset[3] = y0 + 8 * stride + 8;
        s->block_offset[4] = s->block_offset[5] = uv0;

        if (mb->type != VP56_MB_INTRA) {
            int whole = 0; /* the luma is one copy of whole samples */
            if (!ref->data[0]) {
                for (b = 0; b < 6; b++)
                    pair += mb->n[b];
                continue;
            }
            if (mb->type == VP56_MB_INTER_NOVEC_PF || mb->type == VP56_MB_INTER_NOVEC_GF) {
                s->hdsp.put_pixels_tab[0][0](luma, ref->data[0] + y0, stride, 16);
                s->hdsp.put_pixels_tab[1][0](current->data[1] + uv0, ref->data[1] + uv0, stride_uv, 8);
                s->hdsp.put_pixels_tab[1][0](current->data[2] + uv0, ref->data[2] + uv0, stride_uv, 8);
            } else {
                if (mb->type != VP56_MB_INTER_4V && !s->deblock_filtering && !((mb->mv[0].x | mb->mv[0].y) & 3)) {
                    const int x = col * 16 + mb->mv[0].x / 4, y = row * 16 + mb->mv[0].y / 4;
                    if (x >= 0 && y >= 0 && x + 16 <= s->plane_width[0] && y + 16 <= s->plane_height[0]) {
                        s->hdsp.put_pixels_tab[0][0](luma, ref->data[0] + y * stride + x, stride, 16);
                        whole = 1;
                    }
                }
                memcpy(s->mv, mb->mv, sizeof(s->mv));
                for (b = whole ? 4 : 0; b < 6; b++) {
                    const int plane = ff_vp56_b2p[b];
                    vp56_mc(s, b, plane, ref->data[plane], s->stride[plane], 16 * col + (b & 1 && b < 4 ? 8 : 0),
                            16 * row + (b & 2 ? 8 : 0));
                }
            }
        }
        for (b = 0; b < 6; b++) {
            const int plane = ff_vp56_b2p[b];
            pair = vp6_render_block(s, mb, b, current->data[plane] + s->block_offset[b], s->stride[plane], block, pair);
        }
    }
}

/* The next parsed row until none is left: who 0 is the parsing thread, once all are parsed; 1 its helper. */
static void vp6_render_rows(VP6Rows *r, int who)
{
    for (;;) {
        int row = __atomic_load_n(&r->next, __ATOMIC_RELAXED), parsed;
        if (row >= r->mb_height)
            return;
        parsed = __atomic_load_n(&r->parsed, __ATOMIC_ACQUIRE);
        if (row >= parsed) {
            ff_vp6_threads.wait(&r->parsed, parsed);
            continue;
        }
        if (!__atomic_compare_exchange_n(&r->next, &row, row + 1, 0, __ATOMIC_RELAXED, __ATOMIC_RELAXED))
            continue;
        if (!__atomic_load_n(&r->failed, __ATOMIC_RELAXED))
            vp6_render_row(r, who, row);
    }
}

static void vp6_help(void *rows)
{
    vp6_render_rows(rows, 1);
}

static int vp6_decode_rows(VP56Context *s)
{
    VP6Rows *const r = vp6_rows_get(s);
    const VP56Model *const model = s->modelp;
    VP6Bools modes;
    VP6Bits coeffs = {0, s->gb.buffer, s->gb.buffer + (s->gb.size_in_bits >> 3), 0};
    int row, i, j, k, ret = 0, helped;

    if (!r)
        return AVERROR(ENOMEM);
    vp6_bools_from(&modes, &s->c);
    for (i = 0; i < 2; i++) {
        vp6_codes_make(&r->dccv[i], model->coeff_dccv[i], vp6_huff_coeff_map, 12);
        vp6_codes_make(&r->runv[i], model->coeff_runv[i], vp6_huff_run_map, 9);
        for (j = 0; j < 3; j++)
            for (k = 0; k < 4; k++)
                vp6_codes_make(&r->ract[i][j][k], model->coeff_ract[i][j][k], vp6_huff_coeff_map, 12);
    }
    memset(r->nb_null, 0, sizeof(r->nb_null));
    for (i = 0; i < 2; i++) {
        memcpy(r->render[i], s, sizeof(*s));
        r->render[i]->edge_emu_buffer = r->edge[i];
    }
    r->chunk = r->used = r->failed = r->parsed = r->next = 0;

    helped = ff_vp6_threads.start && ff_vp6_threads.start(vp6_help, r);
    for (row = 0; row < r->mb_height; row++) {
        ret = vp6_parse_row(r, &modes, &coeffs, row);
        if (ret < 0) {
            __atomic_store_n(&r->failed, 1, __ATOMIC_RELAXED);
            row = r->mb_height - 1;
        }
        __atomic_store_n(&r->parsed, row + 1, __ATOMIC_SEQ_CST);
        if (helped)
            ff_vp6_threads.wake(&r->parsed);
    }
    vp6_render_rows(r, 0);
    if (helped)
        ff_vp6_threads.finish();
    return ret;
}
