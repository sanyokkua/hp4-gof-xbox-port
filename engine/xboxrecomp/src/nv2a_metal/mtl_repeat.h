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

/* The first combiner stage s (1..3) of a fixed-function draw (xform 1) that repeats stage 0's layer, or 0:
 * stage 0 samples a 2D texture and writes a product with texture 0's colour into r0; at least 2 stages run; stage s
 *   - samples the same image and palette with the same texture words as stage 0 (format, wrap, control, pitch,
 *     filter and LOD bias, size, palette, border), in the same 2D texture mode;
 *   - has colour inputs exactly A = tex_s.rgb and B = r0.rgb (either order, unsigned identity), C and D zero;
 *   - writes only the sum, to r0, with no dot product, no mux, scale x2;
 *   - has no texture matrix and no texgen on any component;
 *   - reads the same coordinates as stage 0 (attribute 9 + s vs 9): both absent, the same stored array (address,
 *     type, size, stride), or equal U, V, R, Q at every vertex of the draw (at most 64 vertices); data it cannot
 *     read is not equal. */
int mr_repeat_layer_find(const XlCombState *cs, const Nv2aRawBatch *b);

/* Make stage s pass r0 through: colour r0 x one, C / D zero, the destination kept, no scale. Its alpha, only when it
 * is tex_s.a x r0.a (either order, C / D zero) summed into r0 alone with no mux at scale x1 or x2, becomes r0.a x one
 * with no scale; any other alpha is left exactly as it is. */
void mr_repeat_layer_apply(XlCombState *cs, int s);

/* The switch at a frame boundary: *on = game_value != 0 && env_allowed. 1 when that changed (the caller then lets go
 * of a held batch, so no batch carries a rewritten program across the change). */
int mr_switch_frame(int *on, int game_value, int env_allowed);

#ifdef __cplusplus
}
#endif
#endif
