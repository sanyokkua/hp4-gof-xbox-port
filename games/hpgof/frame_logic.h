/* SPDX-License-Identifier: MIT */
/* Copyright (c) 2026 sanyokkua and contributors. MIT License (see LICENSES/MIT.txt).
 *
 * frame_logic.h -- the menus' gold frame in a wide picture (view.c). The menus' own art is made of tiles at fixed x places
 * on the 640x480 screen (they only slide up and down when a menu opens): a corner of three tiles at each side of the top,
 * a plain wooden beam of thirteen tiles behind them, an ornament at each side of the bottom, and a thin rod from it to
 * the text bar. In a wide picture the corners and ornaments go to the picture's edges as they are, the beam spans the
 * whole width and the rods reach out to the ornaments. Everything else stays in the 4:3 middle. */
#ifndef HPGOF_FRAME_LOGIC_H
#define HPGOF_FRAME_LOGIC_H

typedef enum {
    FRAME_NONE,  /* not a part of the frame that moves */
    FRAME_MOVE,  /* corner, ornament: goes to its edge whole */
    FRAME_BEAM,  /* spans the picture with the other beam tiles: 640 units are the whole width */
    FRAME_ROD    /* its outer end goes with the ornament, its inner end stays at the text bar */
} FramePart;

static inline int frame_near(float a, float b, float tol)
{
    return a - b < tol && b - a < tol;
}

/* The part a tile of x0..x1, y0..y1 (640x480) is; *side is -1 (left) or 1 (right). */
static inline FramePart frame_part(float x0, float x1, float y0, float y1, int *side)
{
    static const struct { float x0, x1, h; int bottom; FramePart part; } k[] = {   /* the left side; the right one mirrors it */
        { -18.3f, 35.0f, 53.3f, 0, FRAME_MOVE }, { 35.0f, 141.7f, 106.7f, 0, FRAME_MOVE },   /* corner */
        { 0.0f, 106.7f, 106.7f, 1, FRAME_MOVE }, { 52.7f, 79.3f, 13.4f, 1, FRAME_ROD },      /* ornament, rod */
    };
    float h = y1 - y0;
    unsigned i;
    int s;
    for (s = -1; s <= 1; s += 2)
        for (i = 0; i < sizeof k / sizeof k[0]; i++) {
            float a = s < 0 ? x0 : 639.8f - x1, b = s < 0 ? x1 : 639.8f - x0;
            if (frame_near(a, k[i].x0, 1.0f) && frame_near(b, k[i].x1, 1.0f) && frame_near(h, k[i].h, 0.5f)
                && (y0 + y1 > 480.0f) == k[i].bottom) {
                *side = s;
                return k[i].part;
            }
        }
    *side = 0;
    return y0 < 0.5f && y1 > -60.0f && frame_near(h, 53.3f, 0.5f) && frame_near(x1 - x0, 53.9f, 1.0f) ? FRAME_BEAM : FRAME_NONE;
}

/* The rod's picture is see-through at both ends (solid from 0.35 to 0.69 of the tile), which the ornament and the bar
 * hide on the 4:3 screen. A longer rod uses the solid middle only: at the tile's left (0) and right (1) end this part of
 * the picture is drawn, and the end stands this far (4:3 units) inside the tile, still under the ornament and the bar. */
#define FRAME_ROD_U0    0.42f
#define FRAME_ROD_U1    0.60f
#define FRAME_ROD_INSET 7.2f

/* x of a vertex in the picture (640 units across it, `wide` times the 4:3 width): the 4:3 middle, or moved to an edge. */
static inline float frame_x(float x, int side, float wide)
{
    return side < 0 ? x / wide : side > 0 ? 640.0f - (640.0f - x) / wide : 320.0f + (x - 320.0f) / wide;
}

/* A picked-up bean (0x1C1D60) flies from the character, in the 3D picture, to its counter in the HUD: x of a vertex at `t`
 * of the way (0..1; 1 at the counter) to a counter at counter_x. It starts where the wide picture shows the character and
 * ends where wv_flush_verts puts the counter (its third of the screen), without a jump between. */
static inline float bean_x(float x, float counter_x, float t, float wide)
{
    int side = counter_x < 640.0f / 3 ? -1 : counter_x > 1280.0f / 3 ? 1 : 0;
    float from = frame_x(x, 0, wide), to = frame_x(x, side, wide);
    t = t > 0.0f ? t < 1.0f ? t : 1.0f : 0.0f;
    return from + (to - from) * t;
}

/* Text drawn with a matrix (a tilted card's): moves its local x, y so that the matrix puts the point in the 4:3 middle.
 * m: row vectors, xs = x m[0] + y m[4] + m[12], ys = x m[1] + y m[5] + m[13]. */
static inline void frame_middle_local(const float m[16], float wide, float *x, float *y)
{
    float xs = *x * m[0] + *y * m[4] + m[12], det = m[0] * m[5] - m[4] * m[1], d = frame_x(xs, 0, wide) - xs;
    if (det > -1e-6f && det < 1e-6f)
        return;
    *x += d * m[5] / det;
    *y -= d * m[1] / det;
}

#endif
