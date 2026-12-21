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

#include <string.h>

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

#define MAX_COMPARED_VERTICES 64u

/* Stage t's texture-coordinate attribute (9 + t) at vertex i, all four components (missing ones 0, 0, 0, 1); 0 =
 * cannot read it. */
static int read_coord(const Nv2aRawBatch *b, int t, uint32_t i, float out[4])
{
    int a = 9 + t;
    if (b->attr_direct & (1u << a)) {
        if (!b->direct[a].ptr || !mu_attr_type_known(b->direct[a].type) || b->direct[a].size < 1)
            return 0;
        mu_attr_value(b->direct[a].ptr + (size_t)i * b->direct[a].stride, b->direct[a].type, b->direct[a].size, out);
        return 1;
    }
    if (!b->attrs)
        return 0;
    memcpy(out, b->attrs + ((size_t)i * NV2A_RAW_ATTRS + (size_t)a) * 4, 4 * sizeof(float));
    return 1;
}

/* Stage s reads the same coordinates as stage 0: both absent; the same stored array (address, type, size, stride);
 * or equal U, V, R, Q at every vertex of the draw (at most MAX_COMPARED_VERTICES; unreadable data: not equal). */
static int same_coords(const Nv2aRawBatch *b, int s)
{
    uint16_t bit0 = 1u << 9, bits = (uint16_t)(1u << (9 + s));
    int has0 = (b->attr_present & bit0) != 0, hass = (b->attr_present & bits) != 0;
    if (!has0 || !hass)
        return !has0 && !hass;
    if ((b->attr_direct & bit0) && (b->attr_direct & bits) && b->direct[9].ptr &&
        b->direct[9].ptr == b->direct[9 + s].ptr && b->direct[9].type == b->direct[9 + s].type &&
        b->direct[9].size == b->direct[9 + s].size && b->direct[9].stride == b->direct[9 + s].stride)
        return 1;
    if (!b->vertex_count || b->vertex_count > MAX_COMPARED_VERTICES)
        return 0;
    for (uint32_t i = 0; i < b->vertex_count; i++) {
        float p[4], q[4];
        if (!read_coord(b, 0, i, p) || !read_coord(b, s, i, q))
            return 0;
        if (p[0] != q[0] || p[1] != q[1] || p[2] != q[2] || p[3] != q[3])
            return 0;
    }
    return 1;
}

/* Stage s samples exactly what stage 0 samples: the image and palette addresses, and the stage's texture words
 * (offset, format, wrap, control (enable, LOD clamps), pitch, filter (LOD bias), size, palette, border colour). */
static int same_texture(const Nv2aRawBatch *b, int s)
{
    static const int words[] = { 0, 1, 2, 3, 4, 5, 7, 8, 9 };
    const uint32_t *st0 = &b->regs[0x1B00u / 4], *sts = &b->regs[(0x1B00u + 0x40u * (uint32_t)s) / 4];
    if (b->tex_va[s] != b->tex_va[0] || b->pal_va[s] != b->pal_va[0])
        return 0;
    for (unsigned i = 0; i < sizeof words / sizeof words[0]; i++)
        if (st0[words[i]] != sts[words[i]])
            return 0;
    return 1;
}

/* Stage 0 writes a product with texture 0's colour into r0: the sum (A x B + C x D) or the product that holds it. */
static int stage0_writes_tex0(const XlCombState *cs)
{
    uint32_t ci = cs->w[XL_CS_COLOR_IN(0)], co = cs->w[XL_CS_COLOR_OUT(0)];
    int in_ab = in_byte(ci, 0) == REG_TEX0 || in_byte(ci, 1) == REG_TEX0;
    int in_cd = in_byte(ci, 2) == REG_TEX0 || in_byte(ci, 3) == REG_TEX0;
    int ab_ok = in_ab && !((co >> 13) & 1u), cd_ok = in_cd && !((co >> 12) & 1u);
    if (((co >> 8) & 0xFu) == REG_R0 && !((co >> 14) & 1u) && (ab_ok || cd_ok))
        return 1;
    if (((co >> 4) & 0xFu) == REG_R0 && ab_ok)
        return 1;
    return (co & 0xFu) == REG_R0 && cd_ok;
}

static int stage_repeats(const XlCombState *cs, const Nv2aRawBatch *b, int s)
{
    uint32_t co = cs->w[XL_CS_COLOR_OUT(s)];
    XlFixedState fx;

    if (xl_stage_mode(cs, s) != xl_stage_mode(cs, 0) || xl_stage_kind(cs, s) != XL_SAMPLE_2D || !same_texture(b, s))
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
    if (b->xform != 1 || !b->regs || stages < 2 || !b->tex_va[0] || xl_stage_kind(cs, 0) != XL_SAMPLE_2D ||
        !stage0_writes_tex0(cs))
        return 0;
    for (int s = 1; s <= 3 && (unsigned)s < stages; s++)
        if (stage_repeats(cs, b, s))
            return s;
    return 0;
}

void mr_repeat_layer_apply(XlCombState *cs, int s)
{
    uint32_t r0_one = (uint32_t)REG_R0 << 24 | (uint32_t)IN_ONE << 16, ao = cs->w[XL_CS_ALPHA_OUT(s)];
    unsigned ascale = (ao & OUT_SCALE_MASK) >> OUT_SCALE_SHIFT;
    cs->w[XL_CS_COLOR_IN(s)] = r0_one;
    cs->w[XL_CS_COLOR_OUT(s)] &= ~OUT_SCALE_MASK;
    /* alpha: only tex_s.a x r0.a summed into r0 alone, no mux, x1 or x2; anything else stays as it is */
    if (product_of(cs->w[XL_CS_ALPHA_IN(s)], (REG_TEX0 + (unsigned)s) | IN_ALPHA, REG_R0 | IN_ALPHA) &&
        ((ao >> 8) & 0xFu) == REG_R0 && !((ao >> 4) & 0xFu) && !(ao & 0xFu) && !((ao >> 12) & 7u) &&
        (ascale == 0 || ascale == OUT_SCALE_X2)) {
        cs->w[XL_CS_ALPHA_IN(s)] = r0_one | (uint32_t)IN_ALPHA << 24;
        cs->w[XL_CS_ALPHA_OUT(s)] = ao & ~OUT_SCALE_MASK;
    }
}

int mr_switch_frame(int *on, int game_value, int env_allowed)
{
    int now = game_value != 0 && env_allowed;
    int changed = now != *on;
    *on = now;
    return changed;
}
