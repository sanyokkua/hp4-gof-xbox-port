/* SPDX-License-Identifier: MIT */
/* Copyright (c) 2026 sanyokkua and contributors. MIT License (see LICENSES/MIT.txt).
 *
 * movie_logic.h -- the pure rules of the movie tweaks (no game memory, so tests/test_movies.c builds it alone).
 *
 * Facts: the game asks for a movie by a name such as AVea.VP6 (the case and the extension vary). Logos: AVea, AVwbie,
 * AVGofLogo. Level story movies: the campsite, DADA, dw, herbology, prefects, Voldemort and three Triwizard intros /
 * outros (and AVTriwizard1IntroE3, named in data.big). AVAttract, AVHarry, AVHermione, AVRon and AVReward are never
 * omitted by name. XInput wButtons: Start 0x0010, Back 0x0020. */
#ifndef HPGOF_MOVIE_LOGIC_H
#define HPGOF_MOVIE_LOGIC_H
#include <stddef.h>
#include <stdint.h>
#include <string.h>

typedef enum { MV_UNKNOWN, MV_LOGO, MV_LEVEL, MV_OTHER } MvKind;
enum { MV_BTN_START = 0x0010, MV_BTN_BACK = 0x0020, MV_BTN_SKIP = MV_BTN_START | MV_BTN_BACK };
enum { MV_CUT_OFF = 0, MV_CUT_PRESS = 1, MV_CUT_PRESS_AND_LEVEL = 2 };

static const char *const mv_logos[] = {"avea", "avwbie", "avgoflogo", 0};
static const char *const mv_levels[] = {
    "avcampsiteintro", "avcampsiteoutro", "avdadaintro", "avdadaoutro", "avdwintro", "avdwoutro",
    "avherbologyintro", "avprefectsintro", "avvoldemortoutro", "avtriwizard1intro", "avtriwizard1outro",
    "avtriwizard2intro", "avtriwizard3intro", "avtriwizard1introe3", 0};
static const char *const mv_others[] = {"avattract", "avharry", "avhermione", "avron", "avreward", 0};

static int mv_lower(int c) { return (c >= 'A' && c <= 'Z') ? c + 32 : c; }

/* The base name (`len` characters at `base`) equals `word` (lower case), ignoring case. */
static int mv_same(const char *base, size_t len, const char *word)
{
    size_t i;
    if (strlen(word) != len)
        return 0;
    for (i = 0; i < len; i++)
        if (mv_lower((unsigned char)base[i]) != word[i])
            return 0;
    return 1;
}

static int mv_in(const char *base, size_t len, const char *const *list)
{
    for (; *list; list++)
        if (mv_same(base, len, *list))
            return 1;
    return 0;
}

/* The name as the game passes it: a folder before the last / or \ and an extension after the last dot may be there. */
static MvKind mv_classify(const char *name)
{
    const char *base = name, *p, *dot = 0;
    size_t len;
    if (!name)
        return MV_UNKNOWN;
    for (p = name; *p; p++) {
        if (*p == '/' || *p == '\\') { base = p + 1; dot = 0; }
        else if (*p == '.') dot = p;
    }
    len = dot ? (size_t)(dot - base) : strlen(base);
    if (mv_in(base, len, mv_logos))  return MV_LOGO;
    if (mv_in(base, len, mv_levels)) return MV_LEVEL;
    if (mv_in(base, len, mv_others)) return MV_OTHER;
    return MV_UNKNOWN;
}

/* 1: the movie is left out when the game asks for it. cutscenes: MV_CUT_*. */
static int mv_omit(MvKind kind, int logos_on, int cutscenes)
{
    if (kind == MV_LOGO)
        return logos_on != 0;
    return kind == MV_LEVEL && cutscenes == MV_CUT_PRESS_AND_LEVEL;
}

/* One movie's press history: the buttons seen at the last look, and whether a Start+Back chord is still held. */
typedef struct { uint16_t prev; int chord, looks; } MvPress;

/* The settings menu's chord guard (xbox_pad.h) gives Start or Back to the game 120 ms late: one held since before the
 * movie would look fresh. So the first looks (one per pass, 60 a second at most) only note what is held. */
enum { MV_FIRST_LOOKS = 10 };

/* A movie starts: whatever is held now is not a fresh press. */
static void mv_press_reset(MvPress *p, uint16_t buttons)
{
    p->prev = (uint16_t)(buttons & MV_BTN_SKIP);
    p->chord = 0;
    p->looks = 0;
}

/* One look at pad 1 during the movie. Returns 1 for a fresh Start or Back press. Not a press: one held at the start
 * (or while the settings menu was open), both buttons together (the settings menu's chord) and what stays held after. */
static int mv_press_step(MvPress *p, uint16_t buttons, int menu_open)
{
    uint16_t now = (uint16_t)(buttons & MV_BTN_SKIP), fresh = (uint16_t)(now & ~p->prev);
    if (now == MV_BTN_SKIP)
        p->chord = 1;
    else if (now == 0)
        p->chord = 0;
    p->prev = now;
    if (p->looks < MV_FIRST_LOOKS) {
        p->looks++;
        return 0;
    }
    return fresh && !p->chord && !menu_open;
}

#endif
