/* SPDX-License-Identifier: MIT */
/* Copyright (c) 2026 sanyokkua and contributors. MIT License (see LICENSES/MIT.txt).
 *
 * tweaks.h -- the movie tweaks' game hooks (tweaks.c), called from hooks.c and options.cpp. */
#ifndef HPGOF_TWEAKS_H
#define HPGOF_TWEAKS_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

/* The two settings rows' choices (options.cpp owns them, so the table test links alone; live, any thread).
 * Skip Logo Movies: 0 Off, 1 On. Skip Cutscenes: 0 Off, 1 Start or Back, 2 Start or Back + No level movies. */
extern volatile int hpgof_skip_logos, hpgof_skip_cutscenes;

/* After the game's XInputGetState for pad 1's port: remembers its buttons (the game's own view of the pad). */
void hpgof_tweaks_pad(uint32_t state);

/* The movie opener 0x68080 (ecx = manager; name = the video name pointer): 1 = leave this movie out. */
int hpgof_movie_omit(uint32_t mgr, uint32_t name);

/* The movie update 0x6BEF0 (player in ecx): 1 = end this movie now, as its natural end does. */
int hpgof_movie_skip_now(uint32_t player);
/* After the game's own update ran: a movie frame was shown (keeps a widescreen picture 4:3). */
void hpgof_movie_updated(uint32_t player);

#ifdef __cplusplus
}
#endif
#endif
