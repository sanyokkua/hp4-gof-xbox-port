/* SPDX-License-Identifier: MIT */
/* Copyright (c) 2026 sanyokkua and contributors. MIT License (see LICENSES/MIT.txt).
 * test_movies.c -- the pure movie rules (movie_logic.h): which names are logos / level movies, and when a pad press
 * may end a playing movie. */
#include <stdio.h>
#include "movie_logic.h"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

static void names(void)
{
    CHECK(mv_classify("AVea") == MV_LOGO);
    CHECK(mv_classify("avea.vp6") == MV_LOGO);
    CHECK(mv_classify("AVea.VP6") == MV_LOGO);
    CHECK(mv_classify("AVwbie") == MV_LOGO);
    CHECK(mv_classify("AVGofLogo.vp6") == MV_LOGO);
    CHECK(mv_classify("movies\\AVGOFLOGO.VP6") == MV_LOGO);
    CHECK(mv_classify("D:\\movies/avea.vp6") == MV_LOGO);
    CHECK(mv_classify("AVcampsiteIntro") == MV_LEVEL);
    CHECK(mv_classify("avcampsiteoutro.VP6") == MV_LEVEL);
    CHECK(mv_classify("AVdadaIntro") == MV_LEVEL);
    CHECK(mv_classify("AVdadaOutro") == MV_LEVEL);
    CHECK(mv_classify("AVdwIntro") == MV_LEVEL);
    CHECK(mv_classify("AVdwOutro") == MV_LEVEL);
    CHECK(mv_classify("AVherbologyIntro") == MV_LEVEL);
    CHECK(mv_classify("AVprefectsIntro") == MV_LEVEL);
    CHECK(mv_classify("AVvoldemortOutro") == MV_LEVEL);
    CHECK(mv_classify("AVTriwizard1Intro") == MV_LEVEL);
    CHECK(mv_classify("AVTriwizard1Outro") == MV_LEVEL);
    CHECK(mv_classify("AVTriwizard2Intro.vp6") == MV_LEVEL);
    CHECK(mv_classify("AVTriwizard3Intro") == MV_LEVEL);
    CHECK(mv_classify("AVTriwizard1IntroE3.vp6") == MV_LEVEL);
    CHECK(mv_classify("AVAttract") == MV_OTHER);
    CHECK(mv_classify("AVHarry.vp6") == MV_OTHER);
    CHECK(mv_classify("AVHermione") == MV_OTHER);
    CHECK(mv_classify("AVRon") == MV_OTHER);
    CHECK(mv_classify("AVReward") == MV_OTHER);
    CHECK(mv_classify("AVunknown") == MV_UNKNOWN);
    CHECK(mv_classify("AVeaX") == MV_UNKNOWN);
    CHECK(mv_classify("AV") == MV_UNKNOWN);
    CHECK(mv_classify("") == MV_UNKNOWN);
    CHECK(mv_classify(0) == MV_UNKNOWN);
}

static void omission(void)
{
    CHECK(!mv_omit(MV_LOGO, 0, 1));
    CHECK(mv_omit(MV_LOGO, 1, 0));            /* logos follow their own row, whatever the cutscene row says */
    CHECK(!mv_omit(MV_LEVEL, 1, 1));
    CHECK(!mv_omit(MV_LEVEL, 0, 0));
    CHECK(mv_omit(MV_LEVEL, 0, 2));
    CHECK(!mv_omit(MV_OTHER, 1, 2));          /* attract, character and reward movies: manual skip only */
    CHECK(!mv_omit(MV_UNKNOWN, 1, 2));
    CHECK(!mv_omit(MV_LOGO, 0, 2));
}

/* a movie starts with `held` down; its first looks pass */
static void movie_on(MvPress *p, uint16_t held)
{
    mv_press_reset(p, held);
    for (int i = 0; i < MV_FIRST_LOOKS; i++)
        CHECK(!mv_press_step(p, held, 0));
}

static void presses(void)
{
    MvPress p;
    /* a fresh Start press skips */
    /* Back held since before the movie reaches the game only now (the chord guard's 120 ms): not a press */
    mv_press_reset(&p, 0);
    for (int i = 0; i < 9; i++)
        CHECK(!mv_press_step(&p, i < 8 ? 0 : MV_BTN_BACK, 0));
    for (int i = 0; i < 20; i++)
        CHECK(!mv_press_step(&p, MV_BTN_BACK, 0));
    CHECK(!mv_press_step(&p, 0, 0));
    CHECK(mv_press_step(&p, MV_BTN_BACK, 0));

    movie_on(&p, 0);
    CHECK(!mv_press_step(&p, 0, 0));
    CHECK(mv_press_step(&p, MV_BTN_START, 0));
    /* a fresh Back press skips */
    movie_on(&p, 0);
    CHECK(mv_press_step(&p, MV_BTN_BACK, 0));
    /* other buttons never skip */
    movie_on(&p, 0);
    CHECK(!mv_press_step(&p, 0x1000, 0));
    /* held from before the movie: no skip while held; a new press after a release does */
    movie_on(&p, MV_BTN_START);
    CHECK(!mv_press_step(&p, MV_BTN_START, 0));
    CHECK(!mv_press_step(&p, MV_BTN_START, 0));
    CHECK(!mv_press_step(&p, 0, 0));
    CHECK(mv_press_step(&p, MV_BTN_START, 0));
    /* history resets per movie: the held state of the previous movie is gone */
    movie_on(&p, 0);
    CHECK(mv_press_step(&p, MV_BTN_START, 0));
    movie_on(&p, 0);
    CHECK(mv_press_step(&p, MV_BTN_START, 0));
    /* the chord (both at once) never skips, nor the press that is still held after it */
    movie_on(&p, 0);
    CHECK(!mv_press_step(&p, MV_BTN_START | MV_BTN_BACK, 0));
    CHECK(!mv_press_step(&p, MV_BTN_START, 0));
    CHECK(!mv_press_step(&p, 0, 0));
    CHECK(mv_press_step(&p, MV_BTN_BACK, 0));
    /* the menu open: no skip, and a press held while it closes is not fresh */
    movie_on(&p, 0);
    CHECK(!mv_press_step(&p, MV_BTN_START, 1));
    CHECK(!mv_press_step(&p, MV_BTN_START, 0));
    CHECK(!mv_press_step(&p, 0, 1));
    CHECK(mv_press_step(&p, MV_BTN_BACK, 0));
}

int main(void)
{
    names();
    omission();
    presses();
    if (fails) { printf("%d failure(s)\n", fails); return 1; }
    printf("test_movies: ok\n");
    return 0;
}
