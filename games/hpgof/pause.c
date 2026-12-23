/* SPDX-License-Identifier: MIT */
/* Copyright (c) 2026 sanyokkua and contributors. MIT License (see LICENSES/MIT.txt).
 *
 * pause.c -- opening the settings menu pauses Goblet of Fire with the game's own pause.
 *
 * Facts (disassembly): the pad update 0x1DA324 calls XInputGetState once per pad object (0x1DA411, return 0x1DA416)
 * with the object's port at [obj+0x10] and the state buffer on its stack; Start is word bit 0x0010. The game manager
 * [0x338A60] holds its state at +8: 6 running, 4 paused, 7..10 and 12 loading. Start on a pad that is not in the game
 * joins a second player (drop-in), so only pad 1's port is ever pressed: the first port the game polls (the bus
 * plugs pad 1 first and a second pad only after it, and root port 1 is XInput port 2, seen in a run). A movie plays
 * while the manager [0x37AD14] has a player at +4 whose byte +0x49 is 1.
 *
 * The overlay (its own thread) says that it is open; the game thread presses. Start is held on pad 1's port until the
 * state is 4 or 12 polls went by (a 20 Hz tick must see it; in play a poll comes about every 50 ms), then released for one
 * poll, so the pause menu does not close again. Closing the menu lets Start go at the next poll. Not in play (another
 * state, or a movie): nothing is pressed, the log says why, and the game is paused when play starts, if the menu is still
 * open then. The rule itself is pause_logic.h (tests/test_pause.c). */
#define RECOMP_GENERATED_CODE 1
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include "recomp_funcs.h"
#include "pause.h"
#include "pause_logic.h"

#define GAME_MGR      0x00338A60u
#define MOVIE_MGR     0x0037AD14u
#define ST_RUNNING    6u
#define ST_PAUSED     4u
#define BTN_START     0x0010u

static _Atomic unsigned s_open;   /* the number of the settings menu's opening, 0 while it is closed */

void overlay_host_pause(int paused)
{
    static _Atomic unsigned openings;
    atomic_store(&s_open, paused ? atomic_fetch_add(&openings, 1) + 1 : 0);
}

static uint32_t game_state(void)
{
    uint32_t mgr = MEM32(GAME_MGR);
    return mgr ? MEM32(mgr + 8) : 0xFFFFFFFFu;
}

static int movie_playing(void)
{
    uint32_t mgr = MEM32(MOVIE_MGR), player = mgr ? MEM32(mgr + 4) : 0;
    return player && MEM8(player + 0x49) == 1;
}

static void set_start(uint32_t state, int down, uint32_t *packet)
{
    uint16_t w = MEM16(state + 4);
    MEM16(state + 4) = (uint16_t)(down ? (w | BTN_START) : (w & ~BTN_START));
    MEM32(state) = ++*packet;               /* a new packet number: the game sees a change */
}

int hpgof_pause_pad(uint32_t port, uint32_t state)
{
    static uint32_t packet = 0x30000000u, pad1_port = 0xFFFFFFFFu;
    static PauseStep step;
    uint32_t game = game_state();
    int movie = movie_playing();

    if (pad1_port == 0xFFFFFFFFu) {
        pad1_port = port;
        fprintf(stderr, "[pause] pad 1 is on port %u: the settings menu's pause presses only there\n", port);
    }
    if (port != pad1_port)
        return 0;
    int held = step.held;
    int holding = step.id != 0;
    switch (ps_step(&step, atomic_load(&s_open), game == ST_PAUSED ? PS_PAUSED : game == ST_RUNNING && !movie ? PS_PLAY : PS_OTHER)) {
    case PS_WAIT:
        fprintf(stderr, "[pause] settings menu: not in play (state %u, movie %d), the pause waits for play\n", game, movie);
        break;
    case PS_PRESS:
        if (!holding)
            fprintf(stderr, "[pause] settings menu: pausing the game (Start on port %u)\n", port);
        set_start(state, 1, &packet);
        break;
    case PS_RELEASE:
    case PS_GIVE_UP:
        fprintf(stderr, game == ST_PAUSED ? "[pause] paused (state 4) after %d polls\n"
                                          : "[pause] not paused after %d polls (state %u)\n", held, game);
        set_start(state, 0, &packet);
        break;
    case PS_NONE:
        break;
    }
    return 1;
}
