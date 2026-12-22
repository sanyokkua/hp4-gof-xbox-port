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

int game_main(void) { return recomp_boot("Harry Potter and the Goblet of Fire (Xbox)", 0); }
