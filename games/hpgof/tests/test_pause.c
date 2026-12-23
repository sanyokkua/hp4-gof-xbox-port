/* SPDX-License-Identifier: MIT */
/* Copyright (c) 2026 sanyokkua and contributors. MIT License (see LICENSES/MIT.txt).
 * pause_logic.h: when Start is pressed for the settings menu. One call of ps_step is one poll of pad 1. */
#include <stdio.h>
#include "../pause_logic.h"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAILED line %d: %s\n", __LINE__, #c); fails++; } } while (0)
enum { PLAY = PS_PLAY, PAUSED = PS_PAUSED, OTHER = PS_OTHER };

int main(void)
{
    /* opened in play: held until the game is paused, one released poll, then nothing more */
    PauseStep p = { 0 };
    CHECK(ps_step(&p, 0, PLAY) == PS_NONE);
    CHECK(ps_step(&p, 1, PLAY) == PS_PRESS && ps_step(&p, 1, PLAY) == PS_PRESS);
    CHECK(ps_step(&p, 1, PAUSED) == PS_RELEASE);
    for (int i = 0; i < 30; i++)
        CHECK(ps_step(&p, 1, i < 20 ? PAUSED : PLAY) == PS_NONE);
    CHECK(ps_step(&p, 0, PLAY) == PS_NONE);
    CHECK(ps_step(&p, 2, PLAY) == PS_PRESS);          /* the next opening pauses again */

    /* closed and opened again between two polls: a new opening */
    p = (PauseStep){ 0 };
    CHECK(ps_step(&p, 1, PLAY) == PS_PRESS && ps_step(&p, 1, PAUSED) == PS_RELEASE);
    CHECK(ps_step(&p, 2, PLAY) == PS_PRESS);

    /* closed while Start is held: released at once, no press after it */
    p = (PauseStep){ 0 };
    CHECK(ps_step(&p, 1, PLAY) == PS_PRESS);
    CHECK(ps_step(&p, 0, PLAY) == PS_RELEASE);
    CHECK(ps_step(&p, 0, PLAY) == PS_NONE);

    /* opened in a load or a movie: said once, pressed when play starts */
    p = (PauseStep){ 0 };
    CHECK(ps_step(&p, 1, OTHER) == PS_WAIT);
    CHECK(ps_step(&p, 1, OTHER) == PS_NONE);
    CHECK(ps_step(&p, 1, PLAY) == PS_PRESS);
    /* a movie starts before the pause came: released, and tried again after it */
    CHECK(ps_step(&p, 1, OTHER) == PS_RELEASE);
    CHECK(ps_step(&p, 1, OTHER) == PS_NONE);
    CHECK(ps_step(&p, 1, PLAY) == PS_PRESS && ps_step(&p, 1, PAUSED) == PS_RELEASE);

    /* opened over the game's own pause: nothing is pressed */
    p = (PauseStep){ 0 };
    CHECK(ps_step(&p, 1, PAUSED) == PS_WAIT && ps_step(&p, 1, PAUSED) == PS_NONE && ps_step(&p, 0, PAUSED) == PS_NONE);

    /* a game that does not pause: given up after PS_MAX_HELD polls, not pressed over and over */
    p = (PauseStep){ 0 };
    for (int i = 0; i < PS_MAX_HELD; i++)
        CHECK(ps_step(&p, 1, PLAY) == PS_PRESS);
    CHECK(ps_step(&p, 1, PLAY) == PS_GIVE_UP);
    for (int i = 0; i < 30; i++)
        CHECK(ps_step(&p, 1, PLAY) == PS_NONE);
    if (fails)
        return 1;
    puts("test_pause: ok");
    return 0;
}
