/* SPDX-License-Identifier: MIT */
/* Copyright (c) 2026 sanyokkua and contributors. MIT License (see LICENSES/MIT.txt).
 *
 * pad2_logic.h -- a proof tool: controller 2 from a script on the game's own time (HPGOF_PAD2_STEPS), so that two scripted
 * players do the same in every run. Pure (no game memory): tests/test_pad2.c builds it alone.
 *
 * Format: "level:ms:buttons:ms held,..."; level = the number in the log's "[lock] race start #<n>", the first ms in game
 * time from that start.
 * Buttons, joined with '+': up down left right start back a b x y black white lt rt, and the left stick sl sr su sd.
 * A script with an error in it does not run at all. */
#ifndef HPGOF_PAD2_LOGIC_H
#define HPGOF_PAD2_LOGIC_H
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

enum { P2_MAX = 256 };
typedef struct { long level, at, hold; uint8_t pad[18]; } P2Step;   /* pad: XINPUT_GAMEPAD's bytes */

static const struct { const char *name; uint8_t byte, bits; } p2_names[] = {
    {"up", 0, 0x01}, {"down", 0, 0x02}, {"left", 0, 0x04}, {"right", 0, 0x08}, {"start", 0, 0x10}, {"back", 0, 0x20},
    {"a", 2, 0xFF}, {"b", 3, 0xFF}, {"x", 4, 0xFF}, {"y", 5, 0xFF}, {"black", 6, 0xFF}, {"white", 7, 0xFF},
    {"lt", 8, 0xFF}, {"rt", 9, 0xFF}};
static const struct { const char *name; uint8_t byte; int16_t value; } p2_sticks[] = {
    {"sl", 10, -32767}, {"sr", 10, 32767}, {"su", 12, 32767}, {"sd", 12, -32767}};

static int p2_button(const char *name, size_t len, uint8_t pad[18])
{
    for (size_t i = 0; i < sizeof p2_names / sizeof p2_names[0]; i++)
        if (strlen(p2_names[i].name) == len && !memcmp(p2_names[i].name, name, len)) {
            pad[p2_names[i].byte] |= p2_names[i].bits;
            return 1;
        }
    for (size_t i = 0; i < sizeof p2_sticks / sizeof p2_sticks[0]; i++)
        if (strlen(p2_sticks[i].name) == len && !memcmp(p2_sticks[i].name, name, len)) {
            pad[p2_sticks[i].byte] = (uint8_t)p2_sticks[i].value;
            pad[p2_sticks[i].byte + 1] = (uint8_t)((uint16_t)p2_sticks[i].value >> 8);
            return 1;
        }
    return 0;
}

/* A decimal number followed by `end` (or by the text's end when `end` is ','); moves *p behind it. */
static int p2_number(const char **p, char end, long *out)
{
    char *stop;
    if (**p < '0' || **p > '9')
        return 0;
    *out = strtol(*p, &stop, 10);
    if (*stop != end && !(end == ',' && !*stop))
        return 0;
    *p = *stop ? stop + 1 : stop;
    return 1;
}

/* The number of steps, or -1 on an error. */
static int p2_parse(const char *text, P2Step steps[P2_MAX])
{
    int n = 0;
    while (*text) {
        P2Step *s = &steps[n];
        if (n == P2_MAX)
            return -1;
        memset(s, 0, sizeof *s);
        if (!p2_number(&text, ':', &s->level) || !p2_number(&text, ':', &s->at))
            return -1;
        for (;;) {
            size_t len = strcspn(text, "+:");
            if (!text[len] || !p2_button(text, len, s->pad))
                return -1;
            text += len + 1;
            if (text[-1] == ':')
                break;
        }
        if (!p2_number(&text, ',', &s->hold))
            return -1;
        n++;
    }
    return n;
}

/* The pad at `ms` of level start `level`: every step that is on; neutral when none is. */
static void p2_pad(const P2Step *steps, int n, long level, long ms, uint8_t pad[18])
{
    memset(pad, 0, 18);
    for (int i = 0; i < n; i++)
        if (steps[i].level == level && ms >= steps[i].at && ms - steps[i].at < steps[i].hold)
            for (int k = 0; k < 18; k++)
                pad[k] |= steps[i].pad[k];
}

#endif
