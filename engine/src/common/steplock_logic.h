/* SPDX-License-Identifier: MIT */
/* Copyright (c) 2026 sanyokkua and contributors. MIT License (see LICENSES/MIT.txt).
 *
 * steplock_logic.h -- the step lock's pure arithmetic (engine/tests/test_steplock_logic.c).
 *
 * A title whose physics runs fixed steps against timer objects over QueryPerformanceCounter (the console's
 * 733,333,333 Hz, whole milliseconds kept, the remainder carried). On the Xbox every frame flips after the title's
 * present interval in NTSC vblanks (1001/60000 s each), so each frame's timers advance by that much. */
#ifndef STEPLOCK_LOGIC_H
#define STEPLOCK_LOGIC_H

#include <errno.h>
#include <stdint.h>
#include <stdlib.h>

#define SL_TSC_HZ 733333333ull

/* D3D's present field: 1, 2, 3 = 1, 2, 4 vblanks (NV2A flip interval); anything else, one. */
static inline uint32_t sl_field_vblanks(unsigned field)
{
    return field == 2 ? 2u : field == 3 ? 4u : 1u;
}

/* Counter ticks after `vblanks` NTSC vblanks, rounded down; exact for any count (no 64-bit overflow). */
static inline uint64_t sl_vblank_tsc(uint64_t vblanks)
{
    uint64_t q = vblanks * 1001u, s = q / 60000u, r = q % 60000u;
    return s * SL_TSC_HZ + r * SL_TSC_HZ / 60000u;
}

/* D3D's present word (bit 0: 1, bit 1: 2, bit 2: 4 vblanks; 0 = 1) as Swap builds the flip interval from it. A title
 * with no such word (has_word 0) presents every vblank. */
static inline uint32_t sl_present_vblanks(int has_word, uint32_t flags)
{
    uint32_t field = 0;
    if (!has_word || !flags)
        flags = 1;
    if (flags & 1)
        field |= 1;
    if (flags & 2)
        field |= 2;
    if (flags & 4)
        field |= 3;
    return sl_field_vblanks(field);
}

/* ---- the lock's time line in lock units ----
 * A lock unit is 1/60000 s: an NTSC vblank (1001/60000 s) is 1001 of them and a millisecond 60, so the vblank grid and
 * whole ms are both exact integers and nothing drifts. The lock's time is now = max(vblanks x 1001, floor): the
 * vblanks its presents moved, and a floor that an advance (a title's scheduler with nothing due) raises to the time
 * it waits for. Every reader (ms, N Hz counts, the 733 MHz counter) derives from that one value, rounded down. */
#define SL_UNITS_HZ 60000u
#define SL_VBLANK_UNITS 1001u

static inline uint64_t sl_units_now(uint64_t vblanks, uint64_t floor_u)
{
    uint64_t g = vblanks * SL_VBLANK_UNITS;
    return g > floor_u ? g : floor_u;
}

/* a + b, UINT64_MAX when it does not fit ("never") */
static inline uint64_t sl_sat_add(uint64_t a, uint64_t b)
{
    uint64_t r;
    return __builtin_add_overflow(a, b, &r) ? UINT64_MAX : r;
}

/* floor(u * hz / 60000); UINT64_MAX when it does not fit in 64 bits */
static inline uint64_t sl_units_ticks(uint64_t u, uint64_t hz)
{
    uint64_t r;
    if (__builtin_mul_overflow(u / SL_UNITS_HZ, hz, &r))
        return UINT64_MAX;
    return sl_sat_add(r, u % SL_UNITS_HZ * hz / SL_UNITS_HZ);
}

/* GetTickCount's meaning: whole ms elapsed, rounded down */
static inline uint64_t sl_units_ms(uint64_t u)
{
    return u / 60u;
}

/* ms in units; UINT64_MAX ("never") when out of range */
static inline uint64_t sl_ms_units(uint64_t ms)
{
    return ms > UINT64_MAX / 60u ? UINT64_MAX : ms * 60u;
}

static inline uint64_t sl_units_us(uint64_t u)
{
    return sl_units_ticks(u, 1000000u);
}

/* the console's 733,333,333 Hz counter; sl_units_tsc(v * 1001) == sl_vblank_tsc(v) */
static inline uint64_t sl_units_tsc(uint64_t u)
{
    return sl_units_ticks(u, SL_TSC_HZ);
}

/* The first unit at which an hz count reaches n: ceil(n * 60000 / hz); UINT64_MAX ("never") for hz 0 or out of range. */
static inline uint64_t sl_tick_units(uint64_t hz, uint64_t n)
{
    uint64_t r;
    if (!hz || __builtin_mul_overflow(n / hz, (uint64_t)SL_UNITS_HZ, &r))
        return UINT64_MAX;
    return sl_sat_add(r, (n % hz * SL_UNITS_HZ + hz - 1) / hz);
}

/* An advance to `to_u`: 1 and the floor raised when it is ahead of now; 0 (nothing changed) when it is now or behind.
 * The floor may lead the vblank grid by less than two vblanks (the vblank on screen and the next, which the next
 * present ends, as in sl_pace_ntsc); only a longer jump moves the vblank count, to one vblank short of the floor. So
 * a jump inside that window leaves the count, and the next present's time is max(grid, floor): presents keep the
 * 1001-unit grid (a present the floor already passed takes no time), the vblank count stays the lock's time within
 * two vblanks, and a title's scheduler that waits on its own deadline (the pump model in test_steplock_logic.c)
 * presents once a vblank: presents = vblanks. Moving the count to every whole vblank the floor passes instead shifts
 * such a pump into another, equally fast regime with vblanks that have no present. */
static inline int sl_advance(uint64_t *vblanks, uint64_t *floor_u, uint64_t to_u)
{
    if (to_u == UINT64_MAX || to_u <= sl_units_now(*vblanks, *floor_u))   /* never, now or behind */
        return 0;
    *floor_u = to_u;
    if (to_u / SL_VBLANK_UNITS > *vblanks + 1)
        *vblanks = to_u / SL_VBLANK_UNITS - 1;
    return 1;
}

/* Whole vblanks in `us` microseconds of host time, the rest left in *rest_us. */
static inline uint64_t sl_us_vblanks(uint64_t us, uint64_t *rest_us)
{
    uint64_t n = us * 60000u / 1001000000u;
    *rest_us = us - (n * 1001000000u + 59999u) / 60000u;
    if ((int64_t)*rest_us < 0)
        *rest_us = 0;
    return n;
}

/* The lock's anchor: a host time and the lock's time at it, published as one pair (a present, a wait, an advance;
 * an advance's host time is its deadline, ahead of the host while it sleeps). */
typedef struct {
    uint64_t host_us, units;
} SlAnchor;

/* The 2 s rule: 2 s of host time past the anchor's and the lock's time follows real time, in whole vblanks counted
 * from the later of the anchor and the last follow (*follow_us). Returns the vblanks to add. An anchor ahead of the
 * host (an advance asleep) never fires it. */
static inline uint64_t sl_follow(uint64_t anchor_us, uint64_t *follow_us, uint64_t t)
{
    uint64_t from, n, rest;
    if (t <= anchor_us || t - anchor_us <= 2000000u)
        return 0;
    from = *follow_us > anchor_us ? *follow_us : anchor_us;
    n = from < t ? sl_us_vblanks(t - from, &rest) : 0;
    if (n)
        *follow_us = t - rest;
    return n;
}

/* An advance's host deadline: the anchor's host time plus the lock time from the anchor to `to_u`, so a run of jumps
 * stays on the anchor's grid and a late wake-up (oversleep) is not added to the next. Never more than the jump ahead
 * of the host `t`; more than 2 s behind it (a stall), re-anchored at the host: t plus the jump. The caller sleeps
 * until it (none when it is past) and publishes {deadline, to_u} as the new anchor. Saturating. */
static inline uint64_t sl_advance_deadline(SlAnchor a, uint64_t t, uint64_t from_u, uint64_t to_u)
{
    uint64_t jump = to_u > from_u ? sl_units_us(to_u - from_u) : 0;
    uint64_t due = to_u > a.units ? sl_sat_add(a.host_us, sl_units_us(to_u - a.units)) : a.host_us;
    uint64_t cap = sl_sat_add(t, jump);
    if (due > cap)
        due = cap;
    if (t > due && t - due > 2000000u)
        due = cap;
    return due;
}

/* Flip pacing to the console's 59.94 Hz on a host vblank that may run at 60.00 Hz (a title that flips every vblank:
 * one present per loop pass, the step lock's clock one vblank per pass). `flips_vb` counts the NTSC vblanks the
 * flips stand for in the game's time (what each asked for), from `t0_us`; the flip being decided is shown at the
 * next vblank, so up to two vblanks ahead of NTSC time (this flip's included) is the normal state. A flip asking for
 * one vblank (field 1) while more ahead than that is held one more (field 2), its game time still one vblank:
 * about one flip in a thousand on a 60.00 Hz host, none at 59.94 Hz. Far behind (a load, a hitch: more than 8
 * vblanks) the count starts again from now, so the time lost is not made up with a burst of short frames (it
 * cannot be: a flip waits at least one vblank) nor held against later frames. Other fields pass through. */
typedef struct {
    uint64_t t0_us, flips_vb;
} SlPace;

static inline unsigned sl_pace_ntsc(SlPace *p, unsigned field, uint64_t now_us)
{
    uint64_t rest, due;
    if (!p->t0_us || now_us < p->t0_us) {
        p->t0_us = now_us ? now_us : 1;
        p->flips_vb = 0;
    }
    due = sl_us_vblanks(now_us - p->t0_us, &rest);
    if (p->flips_vb + 8 < due) {
        p->t0_us = now_us ? now_us : 1;
        p->flips_vb = 0;
        due = 0;
    }
    p->flips_vb += sl_field_vblanks(field);   /* what the frame stands for in the game's time: what it asked for */
    if (field == 1 && p->flips_vb >= due + 3)
        field = 2;                             /* shown a vblank longer; its game time stays one vblank */
    return field;
}

/* n bytes from 2n hex digits (a pad replay line). 0 when any of them is not a hex digit, out then partly written:
 * sscanf("%2x") on a bad digit left its output unset and the replay read an uninitialised byte. */
static inline int sl_hex_bytes(const char *hex, uint8_t *out, int n)
{
    int i;
    for (i = 0; i < 2 * n; i++) {
        char c = hex[i];
        int v = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10
              : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        if (v < 0)
            return 0;
        if (i & 1)
            out[i / 2] = (uint8_t)(out[i / 2] << 4 | v);
        else
            out[i / 2] = (uint8_t)v;
    }
    return 1;
}

/* One pad replay row, "frame race hex36 [race_no]" as the recorder writes it. 0 for anything else: a field missing,
 * junk after a number, a negative frame, a number out of range (strtoull/strtol saturate and say ERANGE; sscanf's
 * %llu/%ld would be undefined), or a pad that is not 36 hex digits. *race_no is 0 when the row has none. */
static inline int sl_pad_row(const char *line, unsigned long long *frame, long *race, long *race_no, uint8_t pad[18])
{
    const char *p = line, *h;
    char *end;
    unsigned long long fr;
    long r, rn = 0;
    size_t n;

    while (*p == ' ' || *p == '\t')
        p++;
    if (*p < '0' || *p > '9')
        return 0;
    errno = 0;
    fr = strtoull(p, &end, 10);
    if (errno || end == p || (*end != ' ' && *end != '\t'))
        return 0;
    p = end;
    errno = 0;
    r = strtol(p, &end, 10);
    if (errno || end == p || (*end != ' ' && *end != '\t'))
        return 0;
    p = end;
    while (*p == ' ' || *p == '\t')
        p++;
    h = p;
    for (n = 0; h[n] && h[n] != ' ' && h[n] != '\t' && h[n] != '\r' && h[n] != '\n'; n++)
        ;
    if (n != 36 || !sl_hex_bytes(h, pad, 18))
        return 0;
    p = h + n;
    while (*p == ' ' || *p == '\t')
        p++;
    if (*p && *p != '\r' && *p != '\n') {
        errno = 0;
        rn = strtol(p, &end, 10);
        if (errno || end == p)
            return 0;
        p = end;
    }
    for (; *p == ' ' || *p == '\t' || *p == '\r' || *p == '\n'; p++)
        ;
    if (*p)
        return 0;                                 /* anything after the row's fields (e.g. "\rjunk") */
    *frame = fr;
    *race = r;
    *race_no = rn;
    return 1;
}

#endif
