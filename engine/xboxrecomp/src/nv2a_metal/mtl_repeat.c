/*
 * mtl_repeat.c -- a later combiner stage that repeats stage 0's texture layer (see mtl_repeat.h).
 *
 * SPDX-License-Identifier: MIT
 * Copyright (c) 2026 sanyokkua and contributors
 *
 * Combiner words as the NV2A holds them: an input word has A in bits 31..24, B, C, D below; each byte is the
 * register (bits 3..0), 0x10 = its alpha (else rgb, or blue in the alpha portion), mapping in bits 7..5. An output
 * word has the CD destination in bits 3..0, AB in 7..4, the sum in 11..8, CD dot (12), AB dot (13), mux (14) and the
 * scale / bias code in bits 17..15 (2 = x2).
 */
#include "mtl_repeat.h"

#include "mtl_util.h"

#define REG_ZERO 0x0u
#define REG_TEX0 0x8u
#define REG_R0 0xCu
#define IN_ALPHA 0x10u
#define IN_ONE 0x20u                /* zero, unsigned invert: 1 */
#define OUT_SCALE_SHIFT 15
#define OUT_SCALE_MASK (7u << OUT_SCALE_SHIFT)
#define OUT_SCALE_X2 2u

static unsigned in_byte(uint32_t w, int k)  /* k: 0 A, 1 B, 2 C, 3 D */
{
    return (w >> (24 - 8 * k)) & 0xFFu;
}

/* An input that reads 0: the zero register under a mapping that keeps 0 (unsigned identity, signed identity, signed
 * negate); any other mapping of zero gives 1, -1 or -0.5. */
static int input_zero(unsigned byte)
{
    unsigned map = byte >> 5;
    return (byte & 0xFu) == REG_ZERO && (map == 0 || map == 6 || map == 7);
}

/* A x B with exactly {a, b} as A and B (either order), C and D zero. */
static int product_of(uint32_t w, unsigned a, unsigned b)
{
    unsigned A = in_byte(w, 0), B = in_byte(w, 1);
    return ((A == a && B == b) || (A == b && B == a)) && input_zero(in_byte(w, 2)) && input_zero(in_byte(w, 3));
}

/* Texture-coordinate attribute of stage t, vertex i, U and V; 0 = cannot read it. */
static int read_uv(const Nv2aRawBatch *b, int t, uint32_t i, float uv[2])
{
    int a = 9 + t;
    if (b->attr_direct & (1u << a)) {
        float v[4];
        if (!b->direct[a].ptr || !mu_attr_type_known(b->direct[a].type) || b->direct[a].size < 1)
            return 0;
        mu_attr_value(b->direct[a].ptr + (size_t)i * b->direct[a].stride, b->direct[a].type, b->direct[a].size, v);
        uv[0] = v[0];
        uv[1] = v[1];
        return 1;
    }
    if (!b->attrs)
        return 0;
    uv[0] = b->attrs[((size_t)i * NV2A_RAW_ATTRS + (size_t)a) * 4 + 0];
    uv[1] = b->attrs[((size_t)i * NV2A_RAW_ATTRS + (size_t)a) * 4 + 1];
    return 1;
}

static int same_coords(const Nv2aRawBatch *b, int s)
{
    uint16_t bit0 = 1u << 9, bits = (uint16_t)(1u << (9 + s));
    uint32_t n;
    if (!(b->attr_present & bits))
        return 1;                    /* absent: stage s reads a constant */
    if (!(b->attr_present & bit0))
        return 0;
    if ((b->attr_direct & bit0) && (b->attr_direct & bits) && b->direct[9].ptr &&
        b->direct[9].ptr == b->direct[9 + s].ptr && b->direct[9].type == b->direct[9 + s].type &&
        b->direct[9].size == b->direct[9 + s].size && b->direct[9].stride == b->direct[9 + s].stride)
        return 1;                    /* the same stored array */
    n = b->vertex_count < 3 ? b->vertex_count : 3;
    if (!n)
        return 0;
    for (uint32_t i = 0; i < n; i++) {
        float p[2], q[2];
        if (!read_uv(b, 0, i, p) || !read_uv(b, s, i, q))
            return 0;
        if (p[0] != q[0] || p[1] != q[1])
            return 0;
    }
    return 1;
}

static int stage_repeats(const XlCombState *cs, const Nv2aRawBatch *b, int s)
{
    uint32_t co = cs->w[XL_CS_COLOR_OUT(s)];
    XlFixedState fx;

    if (b->tex_va[s] != b->tex_va[0] || xl_stage_mode(cs, s) != xl_stage_mode(cs, 0) ||
        xl_stage_kind(cs, s) != XL_SAMPLE_2D)
        return 0;
    if (!product_of(cs->w[XL_CS_COLOR_IN(s)], REG_TEX0 + (unsigned)s, REG_R0))
        return 0;
    if (((co >> 8) & 0xFu) != REG_R0 || ((co >> 4) & 0xFu) || (co & 0xFu) || ((co >> 12) & 7u) ||
        ((co & OUT_SCALE_MASK) >> OUT_SCALE_SHIFT) != OUT_SCALE_X2)
        return 0;
    xl_fixed_capture(b->regs, 1u << s, &fx);
    if (fx.matrix & (1u << s))
        return 0;
    for (int c = 0; c < 4; c++)
        if (xl_fixed_texgen(&fx, s, c) != XL_GEN_PASS)
            return 0;
    return same_coords(b, s);
}

int mr_repeat_layer_find(const XlCombState *cs, const Nv2aRawBatch *b)
{
    unsigned stages = cs->w[XL_CS_CONTROL] & 0xFFu;
    if (b->xform == 0 || !b->regs || stages < 2 || !b->tex_va[0] || xl_stage_kind(cs, 0) != XL_SAMPLE_2D)
        return 0;
    for (int s = 1; s <= 3 && (unsigned)s < stages; s++)
        if (stage_repeats(cs, b, s))
            return s;
    return 0;
}

void mr_repeat_layer_apply(XlCombState *cs, int s)
{
    uint32_t r0_one = (uint32_t)REG_R0 << 24 | (uint32_t)IN_ONE << 16;
    cs->w[XL_CS_COLOR_IN(s)] = r0_one;
    cs->w[XL_CS_COLOR_OUT(s)] &= ~OUT_SCALE_MASK;
    if (product_of(cs->w[XL_CS_ALPHA_IN(s)], (REG_TEX0 + (unsigned)s) | IN_ALPHA, REG_R0 | IN_ALPHA))
        cs->w[XL_CS_ALPHA_IN(s)] = r0_one | (uint32_t)IN_ALPHA << 24;
}
