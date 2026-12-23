/* SPDX-License-Identifier: MIT */
/* Copyright (c) 2026 sanyokkua and contributors. MIT License (see LICENSES/MIT.txt).
 *
 * pause_logic.h -- when pause.c presses Start for the settings menu (no guest access; tests/test_pause.c). */
#ifndef HPGOF_PAUSE_LOGIC_H
#define HPGOF_PAUSE_LOGIC_H

enum { PS_MAX_HELD = 12 };                              /* polls of pad 1; in play about 20 a second */
typedef enum { PS_OTHER, PS_PLAY, PS_PAUSED } PauseGame;   /* OTHER: menus, a load, a movie */
typedef enum { PS_NONE, PS_WAIT, PS_PRESS, PS_RELEASE, PS_GIVE_UP } PauseAct;   /* WAIT is said once; GIVE_UP also releases */
typedef struct { unsigned id, done, told; int held; } PauseStep;   /* id: the opening Start is held for (0: not held) */

/* One poll of pad 1. open: the number of the menu's opening (1, 2, ...), 0 while it is closed. Start is held until the
 * game is paused; closing the menu, a load or a movie lets it go, and the last two try again when play is back. */
static PauseAct ps_step(PauseStep *p, unsigned open, PauseGame game)
{
    if (p->id) {
        if (game == PS_PLAY && open == p->id && p->held < PS_MAX_HELD) {
            p->held++;
            return PS_PRESS;
        }
        int gave_up = game == PS_PLAY && open == p->id;
        if (gave_up || game == PS_PAUSED)
            p->done = p->id;
        p->id = 0;
        return gave_up ? PS_GIVE_UP : PS_RELEASE;
    }
    if (!open || open == p->done)
        return PS_NONE;
    if (game == PS_PLAY) {
        p->id = open;
        p->held = 1;
        return PS_PRESS;
    }
    if (p->told == open)
        return PS_NONE;
    p->told = open;
    return PS_WAIT;
}
#endif
