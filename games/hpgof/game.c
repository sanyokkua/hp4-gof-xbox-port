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

/* No step lock yet: the frames follow the title's own present interval. The lock comes with the shared virtual
 * millisecond clock (the title steps its world 20 times a second by GetTickCount; notes R1). */
int game_steplock_on(void) { return 0; }

/* The XDK vblank and flip traps (xdk/xdk_hooks.c) report to the step lock. Until the lock comes they pass: no count,
 * and the title's own present interval stays. Replaced by common/steplock.c with the lock. */
void game_steplock_vblank(void) {}
unsigned game_steplock_flip(unsigned asked) { return asked; }

int game_main(void) { return recomp_boot("Harry Potter and the Goblet of Fire (Xbox)", 0); }
