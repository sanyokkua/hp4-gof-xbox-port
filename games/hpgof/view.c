/* SPDX-License-Identifier: MIT */
/* Copyright (c) 2026 sanyokkua and contributors. MIT License (see LICENSES/MIT.txt).
 *
 * view.c -- the picture's shape (Picture 4:3 / 16:9 / Screen). Goblet of Fire draws a 640x480 4:3 picture; the renderer
 * shows it at the picture's shape and the port asks the title for a wider view (Hor+: the height of the view stays).
 *
 * Facts (disassembly, research R3):
 * - The title is told it has a 4:3 TV: XGetVideoFlags 0xF4929 answers without the widescreen bit (hooks.c). Its
 *   widescreen path only stretched the same picture.
 * - 3D projection: 0xAF460 builds the projection from (target, out, vertical FOV, aspect, ...) as P00 = cot(fov/2) /
 *   aspect; the aspect is its fourth argument ([esp+0x10] at entry). Its only caller is the render camera (return
 *   0xB7780). The aspect is multiplied by the widening for that call.
 * - Culling: the render camera's per-frame update 0xB7B80 copies the 4/3 at [0x2C6D5C] into the camera and sets each
 *   view's frustum aspect from it (0xCF260). That constant has no other reader; it is set to 4/3 x the widening.
 * - Game side: the camera manager [0x338A50]+0x3C0 (4/3 from 0x2CEAB8, read by world-to-screen 0x104020 and the bounds
 *   test 0x1045B0 that pick entities and events) is not touched, nor the director's FOV.
 * - 2D: all 2D is drawn in a 640x480 space through the matrix at 0x37C9F0 (four vec4), uploaded as vertex shader
 *   constants c8..c11 by 0xA2EC0 (call 0x29C370 at 0xA30C5, return 0xA30CA), which the frame end 0xA3100 calls only
 *   while [0x37DB18] is set. Not adapted yet (see below). */
#define RECOMP_GENERATED_CODE 1
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include "recomp_funcs.h"
#include "view.h"

double xbox_video_aspect(void);

#define RET_RENDER_PROJ  0x000B7780u
#define CULL_ASPECT      0x002C6D5Cu
#define RET_2D_UPLOAD    0x000A30CAu
#define MATRIX_2D        0x0037C9F0u

float hpgof_view_wide(void)
{
    double a = xbox_video_aspect();
    return a > 1.34 ? (float)(a * 0.75) : 1.0f;
}

void hpgof_view_projection(uint32_t ret)
{
    if (ret == RET_RENDER_PROJ)
        MEMF(esp + 0x10) *= hpgof_view_wide();
}

void hpgof_view_cull(void)
{
    MEMF(CULL_ASPECT) = (4.0f / 3.0f) * hpgof_view_wide();
}

/* 2D: not yet adapted (the menus and the HUD are stretched with the picture, as on a 16:9 Xbox); the upload is logged
 * with HPGOF_VIEW_PROBE while the 2D path is traced. */
int hpgof_view_2d_begin(uint32_t ret)
{
    static int probed;
    if (ret != RET_2D_UPLOAD || probed || !getenv("HPGOF_VIEW_PROBE"))
        return 0;
    probed = 1;
    for (int r = 0; r < 4; r++)
        fprintf(stderr, "[view] 2D c%d = %g %g %g %g\n", 8 + r, MEMF(MATRIX_2D + 16 * r), MEMF(MATRIX_2D + 16 * r + 4),
                MEMF(MATRIX_2D + 16 * r + 8), MEMF(MATRIX_2D + 16 * r + 12));
    return 0;
}

void hpgof_view_2d_end(void) {}
