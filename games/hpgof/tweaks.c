/* SPDX-License-Identifier: MIT */
/* Copyright (c) 2026 sanyokkua and contributors. MIT License (see LICENSES/MIT.txt).
 *
 * tweaks.c -- Skip Logo Movies and Skip Cutscenes for Goblet of Fire (rules: movie_logic.h).
 *
 * Facts (disassembly): the movie opener 0x68080 takes the manager [0x37AD14] in ecx and the video name at [esp+4]; it
 * returns early when [mgr+4] already holds a player, and its callers ignore its result. Without a player [mgr+4] is
 * 0, and the game sees "no movie". The per-frame update 0x6BEF0 gets the player in ecx; its own no-frame branch ends a
 * movie with +0x48 = 1, +0x49 = 0 and al = 1, after which the game's cleanup runs once: a skip leaves exactly that
 * state and never calls teardown 0x6BE60 itself.
 *
 * A press is read from the buttons the game itself got from XInputGetState for pad 1 (the kit's chord guard has
 * already hidden a Start+Back chord and the presses of an open menu); the overlay's own "blocked" flag is checked too.
 * The press history starts at each opener call that begins a movie, from the buttons held at that moment. */
#define RECOMP_GENERATED_CODE 1
#include <stdint.h>
#include <stdio.h>
#include "recomp_funcs.h"
#include "tweaks.h"
#include "movie_logic.h"

int overlay_input_blocked(void);   /* overlay/overlay.h */
void nv2a_mtl_movie_frame(void);   /* nv2a_metal/mtl_renderer.h */

#define MOVIE_MGR  0x0037AD14u
#define NAME_MAX_  63

static volatile uint16_t s_buttons;
static MvPress s_press;

void hpgof_tweaks_pad(uint32_t state) { s_buttons = MEM16(state + 4); }

int hpgof_movie_omit(uint32_t mgr, uint32_t name)
{
    char text[NAME_MAX_ + 1];
    int i;
    if (!mgr || MEM32(mgr + 4))
        return 0;                         /* a movie is already there: the game exits early itself */
    for (i = 0; name && i < NAME_MAX_ && MEM8(name + i); i++)
        text[i] = (char)MEM8(name + i);
    text[i] = 0;
    if (mv_omit(mv_classify(text), hpgof_skip_logos, hpgof_skip_cutscenes)) {
        fprintf(stderr, "[movie] %s: left out (%s)\n", text, mv_classify(text) == MV_LOGO ? "Skip Logo Movies" : "No level movies");
        return 1;
    }
    mv_press_reset(&s_press, s_buttons);
    fprintf(stderr, "[movie] %s: plays (buttons held %04X)\n", text, (unsigned)(s_buttons & MV_BTN_SKIP));
    return 0;
}

int hpgof_movie_skip_now(uint32_t player)
{
    if (hpgof_skip_cutscenes == MV_CUT_OFF || !player || MEM8(player + 0x49) != 1)
        return 0;
    if (!mv_press_step(&s_press, s_buttons, overlay_input_blocked()))
        return 0;
    fprintf(stderr, "[movie] ended by a Start or Back press\n");
    MEM8(player + 0x48) = 1;
    MEM8(player + 0x49) = 0;
    return 1;
}

void hpgof_movie_updated(uint32_t player)
{
    if (player && MEM8(player + 0x49) == 1)
        nv2a_mtl_movie_frame();
}
