/* SPDX-License-Identifier: MIT */
/* Copyright (c) 2026 sanyokkua and contributors. MIT License (see LICENSES/MIT.txt).
 *
 * view.c -- the picture's shape (Picture 4:3 / 16:9 / Screen). Goblet of Fire draws a 640x480 4:3 picture; the renderer
 * shows it at the picture's shape and the port asks the title for a wider view (Hor+: the height of the view stays).
 *
 * Facts (disassembly, research R3):
 * - The title is told it has a 4:3 TV: XGetVideoFlags 0xF4929 answers without the widescreen bit (hooks.c). Its
 *   widescreen path only stretched the same picture.
 * - Drawing and culling share one aspect: the render camera's per-frame update 0xB7B80 copies the 4/3 at [0x2C6D5C]
 *   (no other reader) into each view, 0xCF260 stores it at view+0x140+0x1E8 = view+0x328. The frustum planes 0xCF8F0 are
 *   made from it, and 0xB7610 hands the same field to the projection builder 0xAF460 (P00 = cot(fov/2) / aspect). So
 *   the constant alone, set to 4/3 x the widening, widens both. (Widening the projection's argument as well squeezed the
 *   picture and left the outer edges without objects.)
 * - Game side: the camera manager [0x338A50]+0x3C0 (4/3 from 0x2CEAB8, read by world-to-screen 0x104020 and the bounds
 *   test 0x1045B0 that pick entities and events) is not touched, nor the director's FOV.
 * - 2D (research R3-2D): every menu, HUD, text and movie draw is a mesh whose vertices the CPU writes as final screen
 *   positions (640x480 target pixels, x at +0 and y at +4) into a vertex ring, between the mesh begin 0xA8D30 and one of
 *   the three screen-space submits 0xA9820 / 0xA9950 / 0xA9A90; the GPU draws it later in the frame. At the submit the
 *   mesh's vertices run from the ring cursor kept at its begin to the cursor now (cursor [[0x3F5348]], stride byte
 *   mesh+0x24, index count word mesh+0x22, ring overflow byte [0x3F5355]). The return address of the submit (for text:
 *   of the print 0xC7C50 that made it) names the drawer: HUD meters go to the picture's edges, menus, the pause screen,
 *   popups and text boxes to the 4:3 middle; everything else (bloom and light quads, smaller targets) is left alone.
 *   The menus' gold frame is made of tiles at fixed places: frame_logic.h sends its corners and ornaments to the edges
 *   and lets the straight parts span the width. Text on the tilted save cards (0xA9A90) is local to a matrix and is moved
 *   so that the matrix puts it in the middle too.
 *   Only the ring's copy moves: the game's own layout values stay stock. While a movie plays the renderer shows the
 *   picture 4:3 already (nv2a_mtl_movie_frame), so nothing moves then.
 *   The full-target composites at the frame end (0xA2EC0's matrix c8..c11, 0xA6980) are not touched. */
#define RECOMP_GENERATED_CODE 1
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include "recomp_funcs.h"
#include "view.h"
#include "common/wideview.h"
#include "frame_logic.h"

#define VIEW_ASPECT      0x002C6D5Cu
#define RING_CURSOR      0x003F5348u
#define RING_FULL        0x003F5355u
#define TARGET_W         0x003B3078u   /* + 0x88 * current view */
#define CUR_VIEW         0x00382004u
#define GAME_MGR         0x00338A60u
#define STATE_BOOT       2u            /* [GAME_MGR]+8: logos, title, autosave question; 3 = the menus */
#define MOVIE_MGR        0x0037AD14u
#define RET_TEXT_PLAIN   0x000C7C37u   /* the print's submits */
#define RET_TEXT_MATRIX  0x000C7C08u

void hpgof_view_aspect(void)
{
    MEMF(VIEW_ASPECT) = (4.0f / 3.0f) * wv_wide();
}

/* ---- 2D ---- */
static const uint32_t k_hud[] = {      /* HUD meters, the boost and super magic bars: submits and their text */
    0x1BF356, 0x1C03CB, 0x1C0418, 0x1C0CC1, 0x1C0F1A, 0x1C2966, 0x1C30FA, 0x1C3868, 0x15727A, 0x157EA1,
    0x1BF4E4, 0x1BF52A, 0x1C04B1, 0x1C0512, 0x1C1368, 0x1C13AA, 0x1C156F, 0x1C15C6, 0x1C18BA, 0x1C18FF, 0x1C1B72,
    0x1C1BD5, 0x1C2A02, 0x1C2A6B, 0x1C3198, 0x1C3201, 0 };
static const uint32_t k_apt[] = { 0x651AD, 0x65381, 0x656AA, 0x65857, 0 };   /* Apt shapes: one triangle at a time */
static const uint32_t k_middle[] = {   /* Apt text, pause screen, popups, text box, subtitles, cards, Render2D */
    0x65AC7, 0x15874B, 0x1589A4, 0x158AAB, 0x158B1B, 0x158BFB, 0x15A680, 0x159D69, 0x159DC3, 0x15A7A8, 0x15A804,
    0x48C7A, 0xDA26A, 0x13D6DB, 0x1978FE, 0 };

/* The bean pick-up 0x1C1D60 submits a quad per bean on its way: esi = the HUD object, edi = the bean's state (2: flying, more:
 * at the counter) in the table at +0xA8, its timer (1 -> 0) at +0xE4 + 8 * index, the counter's place at +0x2A0. */
#define RET_BEAN         0x001C2048u

static void bean_flight(uint32_t first, uint32_t n, uint32_t stride)
{
    uint32_t i, index = (edi - esi - 0xA8u) / 4;
    float t = index < 10 && MEM32(edi) == 2 ? 1.0f - MEMF(esi + 0xE4 + 8 * index) : 1.0f;
    for (i = 0; i < n; i++)
        MEMF(first + stride * i) = bean_x(MEMF(first + stride * i), MEMF(esi + 0x2A0), t, wv_wide());
}

static int in_list(const uint32_t *l, uint32_t k)
{
    for (; *l; l++)
        if (*l == k)
            return 1;
    return 0;
}

static int movie_playing(void)
{
    uint32_t mgr = MEM32(MOVIE_MGR), player = mgr ? MEM32(mgr + 4) : 0;
    return player && MEM8(player + 0x49);
}

/* 1 in play and in the pause over it; steady within a frame (a change starts new groups) */
static int hud_edges(void)
{
    uint32_t mgr = MEM32(GAME_MGR), st = mgr ? MEM32(mgr + 8) : 0;
    return st == 6 || st == 4;
}

/* A piece of the menus' gold frame (frame_logic.h), placed for the picture's whole width. 0 when it is not one. */
static int frame_piece(uint32_t first, uint32_t n, uint32_t stride)
{
    float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f, wide = wv_wide();
    uint32_t i, mgr = MEM32(GAME_MGR);
    FramePart part;
    int side;
    /* only in the menus and the pause: the title and the autosave question keep their black sides and 4:3 frame */
    if (n != 6 || stride != 0x14 || !mgr || MEM32(mgr + 8) == STATE_BOOT)
        return 0;
    for (i = 0; i < n; i++) {
        float x = MEMF(first + stride * i), y = MEMF(first + stride * i + 4);
        x0 = x < x0 ? x : x0;
        x1 = x > x1 ? x : x1;
        y0 = y < y0 ? y : y0;
        y1 = y > y1 ? y : y1;
    }
    part = frame_part(x0, x1, y0, y1, &side);
    if (part == FRAME_NONE)
        return 0;
    for (i = 0; part != FRAME_BEAM && i < n; i++) {
        uint32_t v = first + stride * i;
        float x = MEMF(v);
        if (part == FRAME_ROD) {
            int right = x > (x0 + x1) / 2;
            MEMF(v) = frame_x(x + (right ? -FRAME_ROD_INSET : FRAME_ROD_INSET), right == (side > 0) ? side : 0, wide);
            MEM16(v + 0x10) = (uint16_t)(4096.0f * (right ? FRAME_ROD_U1 : FRAME_ROD_U0));   /* 4096 = the whole picture */
        } else {
            MEMF(v) = frame_x(x, side, wide);
        }
    }
    return 1;
}

static const uint32_t k_no_frustum[] = { 0 };
const WideViewAddrs game_wideview_addrs = { k_no_frustum, 0, 0, 640.0f, hud_edges, 0.0f };

static uint32_t s_mesh, s_first, s_text_owner;

void hpgof_view_mesh_begun(uint32_t ctx)
{
    s_mesh = MEM32(ctx);
    s_first = MEM32(MEM32(RING_CURSOR));
}

void hpgof_view_text(uint32_t owner) { s_text_owner = owner; }

void hpgof_view_submit(uint32_t ret, uint32_t mesh)
{
    static int logged;
    uint32_t key, stride, n, first = s_first;
    if (mesh != s_mesh || !mesh)
        return;
    s_mesh = 0;                                     /* a second submit of the mesh is not moved again */
    if (wv_wide() == 1.0f || MEM16(mesh + 0x22) == 0 || MEM8(RING_FULL) || movie_playing()
        || MEM32(TARGET_W + 0x88u * MEM32(CUR_VIEW)) != 640u)
        return;
    key = ret == RET_TEXT_PLAIN || ret == RET_TEXT_MATRIX ? s_text_owner : ret;
    stride = MEM8(mesh + 0x24);
    if (stride < 8)
        return;
    n = (MEM32(MEM32(RING_CURSOR)) - first) / stride;
    if (!logged && getenv("HPGOF_VIEW_PROBE")) {
        logged = 1;
        fprintf(stderr, "[view] first 2D mesh: from %08X, %u vertices of %u bytes, %u indices\n", key, n, stride,
                MEM16(mesh + 0x22));
    }
    if (ret == RET_TEXT_MATRIX) {                   /* vertices local to the matrix, 0xA9A90's third argument */
        uint32_t i, k, at = MEM32(esp + 0xC);
        float m[16];
        for (k = 0; k < 16; k++)
            m[k] = MEMF(at + 4 * k);
        for (i = 0; in_list(k_middle, key) && i < n; i++) {
            float x = MEMF(first + stride * i), y = MEMF(first + stride * i + 4);
            frame_middle_local(m, wv_wide(), &x, &y);
            MEMF(first + stride * i) = x;
            MEMF(first + stride * i + 4) = y;
        }
    } else if (key == RET_BEAN) {
        bean_flight(first, n, stride);
    } else if (in_list(k_hud, key)) {
        wv_flush_verts(first, n, stride, 4);
    } else if (in_list(k_apt, key) && frame_piece(first, n, stride)) {
        return;
    } else if (in_list(k_apt, key) || in_list(k_middle, key)) {
        wv_middle(1);
        wv_flush_verts(first, n, stride, in_list(k_apt, key) ? 3 : 4);
        wv_middle(0);
    }
}
