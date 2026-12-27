/* SPDX-License-Identifier: MIT */
/* Copyright (c) 2026 sanyokkua and contributors. MIT License (see LICENSES/MIT.txt).
 *
 * game.c -- Harry Potter and the Goblet of Fire (Xbox, USA): identity and boot. */
#include "common/boot.h"
#include "common/game_api.h"

/* The player folder and app name stay as in 0.1: ~/Library/Application Support/Harry Potter Goblet of Fire/. */
const char *game_title(void) { return "Harry Potter Goblet of Fire"; }
const char *game_log_name(void) { return "hpgof"; }

/* The sticks pass as they are until the Controls rows are checked in play (phase 4). */
int game_stick_range(void) { return 0; }

#include <stdint.h>
void nv2a_post_set_scene_votes(uint32_t cold, uint32_t warm);   /* nv2a_metal/nv2a_post.h */
int game_main(void) {
    /* Bloom (Effects) runs on the 3D scene once 150 depth-tested draws were seen in a frame (the renderer's default);
     * GoF's scenes draw fewer: at 40 (and 21 while warm) it ran in every frame of play at the campsite and in none of the
     * front end or the logo movies (docs/settings-audit-hpgof.md). */
    nv2a_post_set_scene_votes(40, 21);
    return recomp_boot("Harry Potter and the Goblet of Fire (Xbox)", 0);
}
