/*
 * mtl_repeat.h -- a later combiner stage that repeats stage 0's texture layer (opt-in per game).
 *
 * SPDX-License-Identifier: MIT
 * Copyright (c) 2026 sanyokkua and contributors
 *
 * Some titles feed one base texture to two combiner stages: stage 0 = tex0 x diffuse x 2, then stage s =
 * tex_s x r0 x 2 where tex_s is the same image at the same coordinates, so the colour is squared (over-saturated).
 * For a game that turns it on (nv2a_mtl_repeat_layer_fix), such a stage passes r0 through instead. A heuristic for
 * such titles, not a hardware rule. Plain C, no Metal: the unit test runs all of it.
 */
#ifndef MTL_REPEAT_H
#define MTL_REPEAT_H

#include "../kernel/nv2a_backend.h"
#include "mtl_translate.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The first combiner stage s (1..3) of a transformed draw (not pre-transformed) that repeats stage 0's layer, or 0:
 * stage 0 samples a 2D texture, at least 2 stages run, and stage s
 *   - samples the same texture address as stage 0, in the same 2D texture mode;
 *   - has colour inputs exactly A = tex_s.rgb and B = r0.rgb (either order, unsigned identity), C and D zero;
 *   - writes only the sum, to r0, with no dot product, no mux, scale x2;
 *   - has no texture matrix and no texgen on any component;
 *   - reads the same coordinates as stage 0 (attribute 9 + s): absent (a constant), the same stored array (address,
 *     type, size, stride), or equal U and V over the first up to 3 vertices; data it cannot read is not equal. */
int mr_repeat_layer_find(const XlCombState *cs, const Nv2aRawBatch *b);

/* Make stage s pass r0 through: colour r0 x one, C / D zero, the destination kept, no scale. Its alpha, when it was
 * tex_s.a x r0.a (either order, C / D zero), becomes r0.a x one; any other alpha is left. */
void mr_repeat_layer_apply(XlCombState *cs, int s);

#ifdef __cplusplus
}
#endif
#endif
