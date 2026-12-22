/* SPDX-License-Identifier: MIT */
/* Copyright (c) 2026 sanyokkua and contributors. MIT License (see LICENSES/MIT.txt). */
#include <stdio.h>
#include <stdlib.h>
#include "steplock_logic.h"

static int fails;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

/* The title's own timer arithmetic (FlatOut's sub_0015D970): ms = (delta + carried) * 1000 / freq, remainder carried. */
static uint32_t frames_ms(uint64_t *last, uint64_t *carry, uint64_t now)
{
    uint64_t t = (now - *last) * 1000u + *carry;
    *carry = t % SL_TSC_HZ;
    *last = now;
    return (uint32_t)(t / SL_TSC_HZ);
}

int main(void)
{
    uint64_t rest, last = 0, carry = 0, ms = 0, v = 0;
    int i, n33 = 0, n34 = 0;

    CHECK(sl_field_vblanks(1) == 1 && sl_field_vblanks(2) == 2 && sl_field_vblanks(3) == 4);
    CHECK(sl_field_vblanks(0) == 1 && sl_field_vblanks(7) == 1);
    CHECK(sl_vblank_tsc(0) == 0);
    CHECK(sl_vblank_tsc(60000) == 1001u * SL_TSC_HZ);         /* 60000 vblanks = 1001 s */
    CHECK(sl_vblank_tsc(1) == 1001u * SL_TSC_HZ / 60000u);
    CHECK(sl_vblank_tsc(1000000000ull) > sl_vblank_tsc(999999999ull));   /* no overflow at a billion */
    /* monotonic, and each vblank is 12,234,444 or 12,234,445 ticks */
    for (i = 1; i < 200000; i++) {
        uint64_t d = sl_vblank_tsc((uint64_t)i) - sl_vblank_tsc((uint64_t)i - 1);
        if (d != 12234444u && d != 12234445u) { CHECK(0); break; }
    }
    /* 30 fps frames (2 vblanks): the timer sees 33 or 34 ms, 1001 ms every 30 frames */
    for (i = 0; i < 3000; i++) {
        uint32_t m;
        v += 2;
        m = frames_ms(&last, &carry, sl_vblank_tsc(v));
        n33 += m == 33;
        n34 += m == 34;
        ms += m;
    }
    CHECK(n33 + n34 == 3000);
    CHECK(ms == 100099u || ms == 100100u);   /* 3000 frames = 100.1 s, the counter rounded down */
    CHECK(sl_us_vblanks(0, &rest) == 0 && rest == 0);
    CHECK(sl_us_vblanks(1001000000u, &rest) == 60000 && rest == 0);   /* 1001 s */
    CHECK(sl_us_vblanks(16684, &rest) == 1 && rest == 0);
    CHECK(sl_us_vblanks(16683, &rest) == 0 && rest == 16683);

    /* NTSC pacing over a 60.00 Hz host vblank: flips asking for 1 vblank, one host vblank apart (16,667 us). Over
     * 60,000 host vblanks (1000 s) the flips use 59,940 NTSC vblanks' worth of time: one flip in about 1000 is held
     * a second vblank, and none is held twice in a row. */
    {
        SlPace p = { 0, 0 };
        uint64_t t = 1000000u, held = 0, flips = 0;
        int last_held = 0, twice = 0;
        for (i = 0; i < 60000; i++) {
            unsigned f = sl_pace_ntsc(&p, 1, t);
            CHECK(f == 1 || f == 2);
            if (f == 2) {
                held++;
                twice += last_held;
            }
            last_held = f == 2;
            flips++;
            t += 16667u * f;     /* a held flip shows two host vblanks */
        }
        CHECK(twice == 0);
        /* about one in a thousand flips held: 60,000 flips take 60,000 + held host vblanks of 16,667 us; that is
         * 1001/60000 s per flip on average (NTSC), within one flip */
        CHECK(held >= 50 && held <= 70);
        {
            double per_flip_us = (double)(t - 1000000u) / (double)flips;
            CHECK(per_flip_us > 16683.0 - 1.0 && per_flip_us < 16683.4 + 1.0);
        }
        /* other intervals pass through; a long hitch (far behind) starts the count again, so no burst of holds */
        CHECK(sl_pace_ntsc(&p, 2, t) == 2);
        CHECK(sl_pace_ntsc(&p, 3, t) == 3);
        t += 5000000u;
        CHECK(sl_pace_ntsc(&p, 1, t) == 1);
        CHECK(p.t0_us == t && p.flips_vb == 1);          /* the count started again at the hitch */
        CHECK(sl_pace_ntsc(&p, 1, t + 16667u) == 1);
        /* after it, the same holds as a fresh pacer from the same moment */
        {
            SlPace q = { 0, 0 };
            uint64_t u = t + 2 * 16667u;
            int k, same = 1;
            CHECK(sl_pace_ntsc(&q, 1, t) == 1 && sl_pace_ntsc(&q, 1, t + 16667u) == 1);
            for (k = 0; k < 5000; k++, u += 16667u)
                same &= sl_pace_ntsc(&p, 1, u) == sl_pace_ntsc(&q, 1, u);
            CHECK(same);
        }
    }
    /* a host vblank at the console's own 59.94 Hz (16,683 us): nothing to hold */
    {
        SlPace p = { 0, 0 };
        uint64_t t = 5u, held = 0;
        for (i = 0; i < 60000; i++) {
            unsigned f = sl_pace_ntsc(&p, 1, t);
            held += f == 2;
            t += 16683u * f + (i % 3 == 0);   /* 16,683.33 us */
        }
        CHECK(held == 0);
    }
    {   /* pad replay lines: 2n hex digits for n bytes, anything else is refused, never half-read */
        uint8_t b[3] = { 0xEE, 0xEE, 0xEE };
        CHECK(sl_hex_bytes("00FfA5", b, 3) && b[0] == 0x00 && b[1] == 0xFF && b[2] == 0xA5);
        CHECK(!sl_hex_bytes("00FZA5", b, 3));
        CHECK(!sl_hex_bytes("00FF", b, 3));      /* short */
        CHECK(!sl_hex_bytes("0 FFA5", b, 3));
        CHECK(!sl_hex_bytes("-1FFA5", b, 3));
    }
    {   /* whole pad replay rows: "frame race hex36 [race_no]"; a bad or out-of-range number refuses the row */
        unsigned long long fr = 0;
        long race = 0, race_no = 7;
        uint8_t pad[18];
        const char *hex = "000102030405060708090a0b0c0d0e0f1011";
        char row[160];
        snprintf(row, sizeof row, "12 -1 %s\n", hex);
        CHECK(sl_pad_row(row, &fr, &race, &race_no, pad) && fr == 12 && race == -1 && race_no == 0 && pad[17] == 0x11);
        snprintf(row, sizeof row, "12 30 %s 3\n", hex);
        CHECK(sl_pad_row(row, &fr, &race, &race_no, pad) && race == 30 && race_no == 3);
        snprintf(row, sizeof row, "12 30 %s\n", "0001");
        CHECK(!sl_pad_row(row, &fr, &race, &race_no, pad));                       /* short pad */
        snprintf(row, sizeof row, "99999999999999999999999 30 %s\n", hex);
        CHECK(!sl_pad_row(row, &fr, &race, &race_no, pad));                       /* frame overflows */
        snprintf(row, sizeof row, "12 99999999999999999999999 %s\n", hex);
        CHECK(!sl_pad_row(row, &fr, &race, &race_no, pad));                       /* race overflows */
        snprintf(row, sizeof row, "12 30 %s x\n", hex);
        CHECK(!sl_pad_row(row, &fr, &race, &race_no, pad));                       /* junk race_no */
        snprintf(row, sizeof row, "12 30 %s\rjunk\n", hex);
        CHECK(!sl_pad_row(row, &fr, &race, &race_no, pad));                       /* junk after a CR */
        snprintf(row, sizeof row, "12 30 %s 3\rjunk\n", hex);
        CHECK(!sl_pad_row(row, &fr, &race, &race_no, pad));                       /* and after race_no's CR */
        snprintf(row, sizeof row, "12 30 %s\r\n", hex);
        CHECK(sl_pad_row(row, &fr, &race, &race_no, pad) && race_no == 0);        /* a CRLF row */
        CHECK(!sl_pad_row("\n", &fr, &race, &race_no, pad));
        CHECK(!sl_pad_row("-3 30 000102030405060708090a0b0c0d0e0f1011\n", &fr, &race, &race_no, pad));
    }
    {   /* the present word: D3D's flag bits as vblanks; a title with no word (0) gets one vblank a present */
        CHECK(sl_present_vblanks(1, 0x80000002u) == 2 && sl_present_vblanks(1, 1) == 1);
        CHECK(sl_present_vblanks(1, 4) == 4 && sl_present_vblanks(1, 0) == 1);
        CHECK(sl_present_vblanks(0, 0) == 1 && sl_present_vblanks(0, 0xDEADBEEFu) == 1);
    }
    {   /* the ms clock: lock units of 1/60000 s, a vblank 1001 of them, a ms 60; exact, no drift */
        uint64_t k, prev = 0, bad = 0;
        CHECK(SL_UNITS_HZ == 60000u && SL_VBLANK_UNITS == 1001u);
        CHECK(sl_units_ms(0) == 0 && sl_units_ms(59) == 0 && sl_units_ms(60) == 1);   /* floor */
        CHECK(sl_units_ms(1001) == 16 && sl_units_ms(2002) == 33 && sl_units_ms(3003) == 50);
        CHECK(sl_units_ms(60u * 1001u) == 1001u);                                   /* 60 vblanks = 1001 ms */
        CHECK(sl_units_ms(10000000ull * 1001u) == 166833333ull);                   /* 10^7 vblanks */
        CHECK(sl_units_ms(1000000000ull * 1001u) == 16683333333ull);
        for (k = 1; k <= 10000000ull; k++) {                                     /* 16 or 17 ms a vblank */
            uint64_t m = sl_units_ms(k * 1001u);
            bad += (m - prev != 16 && m - prev != 17);
            prev = m;
        }
        CHECK(bad == 0 && prev == 166833333ull);
        for (k = 0; k < 200000; k += 7)                                            /* one timeline with the TSC */
            bad += sl_units_tsc(k * 1001u) != sl_vblank_tsc(k);
        CHECK(bad == 0);
        CHECK(sl_units_tsc(60000) == SL_TSC_HZ && sl_units_tsc(60) == 733333u);    /* 1 s; 1 ms rounded down */
        CHECK(sl_units_tsc(10000000ull * 1001u) == sl_vblank_tsc(10000000ull));
        CHECK(sl_ms_units(50) == 3000 && sl_units_us(1001) == 16683 && sl_units_us(60000) == 1000000);
        /* N Hz counts: floor(t * hz); 100 Hz = floor(ms / 10) */
        CHECK(sl_units_ticks(0, 100) == 0 && sl_units_ticks(599, 100) == 0 && sl_units_ticks(600, 100) == 1);
        for (k = 0, bad = 0; k < 3000000ull; k += 13)
            bad += sl_units_ticks(k, 100) != sl_units_ms(k) / 10;
        CHECK(bad == 0);
        CHECK(sl_units_ticks(60u * 1001u, 100) == 100);                             /* 1001 ms: 100 ticks */
        CHECK(sl_units_ticks(10000000ull * 1001u, 100) == 16683333ull);
        CHECK(sl_units_ticks(~0ull / 2, 1000) == sl_units_ms(~0ull / 2));          /* no overflow */
        /* the first unit at which an N Hz count reaches n (an advance to the next tick of a poll) */
        CHECK(sl_tick_units(100, 1) == 600 && sl_tick_units(100, 0) == 0 && sl_tick_units(30, 1) == 2000);
        CHECK(sl_tick_units(7, 1) == 8572 && sl_units_ticks(8572, 7) == 1 && sl_units_ticks(8571, 7) == 0);
    }
    {   /* now = max(vblanks x 1001, floor); an advance raises the floor (never back); the floor leads the vblank count
         * by less than two vblanks, a later Swap ends its vblank on the grid, so the present cadence stays on it */
        uint64_t v = 10, fl = 0;
        CHECK(sl_units_now(v, fl) == 10010);
        CHECK(!sl_advance(&v, &fl, 10010) && !sl_advance(&v, &fl, 5000));          /* now or back: nothing */
        CHECK(v == 10 && fl == 0);
        CHECK(sl_advance(&v, &fl, 10500) && v == 10 && sl_units_now(v, fl) == 10500);   /* inside the vblank */
        CHECK(!sl_advance(&v, &fl, 10400) && sl_units_now(v, fl) == 10500);       /* backward ignored */
        v += 1;                                                                     /* a Swap: one vblank */
        CHECK(sl_units_now(v, fl) == 11011);                                        /* on the grid, not 10500+1001 */
        CHECK(sl_advance(&v, &fl, 12500) && v == 11 && sl_units_now(v, fl) == 12500);   /* a vblank ahead: kept */
        v += 1;
        CHECK(sl_units_now(v, fl) == 12500);                                        /* that Swap is absorbed */
        v += 1;
        CHECK(sl_units_now(v, fl) == 13013);                                        /* the next is on the grid */
        CHECK(sl_advance(&v, &fl, 20u * 1001u + 7u) && v == 19 && sl_units_now(v, fl) == 20027);  /* far: count */
        v += 1;
        CHECK(sl_units_now(v, fl) == 20027);
        v += 1;
        CHECK(sl_units_now(v, fl) == 21021);
        CHECK(sl_advance(&v, &fl, 30030) && v == 29 && sl_units_now(v, fl) == 30030);   /* exactly on a vblank */
    }
    {   /* a model of a scheduler pump in 48.16 fixed ms over integer GetTickCount ms (a title's main loop: at most one
         * 50 ms tick and one 16.683 ms render a pass, the render due against the tick deadline D, a busy spin with
         * no Swap when nothing is due). The lock's time moves at each Swap (one vblank) and, on a pass with nothing
         * due, jumps to D: no pass spins forever, every present is one vblank. 4000 passes: 1001 ticks, 2999 renders. */
        const uint64_t Q = 0x320000u, P = 0x10AEF0u;
        uint64_t D = 0, R = 0, hist[2] = { 0, 0 }, now, vb = 0, flo = 0, ticks = 0, renders = 0, jumps = 0, spins = 0;
        unsigned idx = 0;
        int pass;
        for (pass = 0; pass < 4000; pass++) {
            int did = 0;
            now = sl_units_ms(sl_units_now(vb, flo)) << 16;
            if (!(D > now)) {
                D += Q;
                idx ^= 1;
                hist[idx] = D;
                ticks++;
                did = 1;
            }
            if (D < now)
                D = now;
            if (!(R + P > D)) {
                R += P;
                if (R < hist[idx ^ 1])
                    R = hist[idx ^ 1];
                renders++;
                vb += 1;                                         /* its Swap */
                did = 1;
            }
            if (!did) {
                CHECK((D & 0xFFFFu) == 0);                       /* D is whole ms */
                if (sl_advance(&vb, &flo, sl_ms_units(D >> 16)))
                    jumps++;
                else
                    spins++;                                     /* time stood still: a deadlock */
            }
        }
        CHECK(spins == 0);
        CHECK(ticks == 1001 && renders == 2999 && jumps == 1001);
        CHECK(vb == renders);                                    /* presents = vblanks */
        CHECK(sl_units_ms(vb * SL_VBLANK_UNITS) == 50033u);      /* 2999 vblanks */
        CHECK(sl_units_ms(sl_units_now(vb, flo)) == 50050u && D >> 16 == 50050u);   /* the floor: the last jump's D */
        /* rendering off (no Swap): every pass is a tick or a jump to D, 50 ms each */
        {
            uint64_t v2 = 0, f2 = 0, d2 = Q, t2 = 0;
            for (pass = 0; pass < 100; pass++) {
                uint64_t n2 = sl_units_ms(sl_units_now(v2, f2)) << 16;
                if (!(d2 > n2)) {
                    d2 += Q;
                    t2++;
                } else
                    CHECK(sl_advance(&v2, &f2, sl_ms_units(d2 >> 16)));
            }
            CHECK(t2 == 50 && sl_units_ms(sl_units_now(v2, f2)) == 2500u);
            CHECK(f2 - v2 * SL_VBLANK_UNITS < 2 * SL_VBLANK_UNITS);    /* the vblank count kept up */
        }
    }
    {   /* conversions saturate: out of range means "never", not a wrapped small time */
        uint64_t v = 5, fl = 0;
        CHECK(sl_ms_units(UINT64_MAX) == UINT64_MAX && sl_ms_units(UINT64_MAX / 60u + 1u) == UINT64_MAX);
        CHECK(sl_ms_units(UINT64_MAX / 60u) == UINT64_MAX / 60u * 60u);
        CHECK(sl_tick_units(100, UINT64_MAX) == UINT64_MAX && sl_tick_units(0, 1) == UINT64_MAX);
        CHECK(sl_tick_units(1, UINT64_MAX / 60000u + 1u) == UINT64_MAX);
        CHECK(sl_units_tsc(UINT64_MAX) == UINT64_MAX && sl_units_us(UINT64_MAX) == UINT64_MAX);
        CHECK(sl_units_ticks(UINT64_MAX, 1000) == sl_units_ms(UINT64_MAX));
        CHECK(!sl_advance(&v, &fl, UINT64_MAX) && v == 5 && fl == 0);              /* never: nothing moves */
    }
    {   /* the 2 s rule: 2 s of host time past the anchor (the last lock event) and the lock's time follows real time
         * in whole vblanks, as it always did (a game-thread stall of a load); an advance's anchor is its own host
         * deadline, so while it sleeps (the anchor ahead of the host) nothing is added on top of the jump */
        uint64_t f = 0;
        CHECK(sl_follow(1000000u, &f, 2900000u) == 0 && f == 0);                 /* under 2 s */
        CHECK(sl_follow(1000000u, &f, 3500000u) == 149 && f == 1000000u + 2485817u);   /* 2.5 s: 149 vblanks */
        CHECK(sl_follow(1000000u, &f, 3500000u) == 0);                              /* counted once */
        CHECK(sl_follow(1000000u, &f, 3505000u) == 1);                              /* then vblank by vblank */
        f = 0;
        CHECK(sl_follow(6000000u, &f, 4000000u) == 0 && f == 0);                 /* a 5 s jump asleep (anchor ahead) */
        CHECK(sl_follow(6000000u, &f, 7900000u) == 0);                              /* woken, under 2 s */
    }
    {   /* an advance's host deadline from the anchor pair (host us, lock units) */
        SlAnchor a = { 1000000u, 0 };                                               /* the lock's start */
        uint64_t d, t, k, slept = 0;
        CHECK(sl_advance_deadline(a, 1000000u, 0, 3000) == 1050000u);              /* first advance: sleeps 50 ms */
        CHECK(sl_advance_deadline(a, 1030000u, 0, 3000) == 1050000u);              /* 30 ms passed: 20 ms */
        CHECK(sl_advance_deadline(a, 1090000u, 0, 3000) == 1050000u);              /* late: none (d < t) */
        CHECK(sl_advance_deadline(a, 3060000u, 0, 3000) == 3110000u);              /* > 2 s late: re-anchored */
        CHECK(sl_advance_deadline(a, 1000000u, 2000, 3000) == 1016666u);           /* never more than the jump */
        /* render off: a jump of 50 ms each pass, each sleep oversleeping 3 ms; the deadlines stay on the grid of the
         * anchor (no oversleep builds up): 100 jumps take 5 s of host time, not 5.3 s */
        t = a.host_us;
        for (k = 1; k <= 100; k++) {
            d = sl_advance_deadline(a, t, a.units, k * 3000u);
            CHECK(d == 1000000u + k * 50000u);
            slept += d > t ? d - t : 0;
            t = (d > t ? d : t) + 3000u;                                            /* woke 3 ms late */
            a.host_us = d;
            a.units = k * 3000u;
        }
        CHECK(t == 1000000u + 5000000u + 3000u && slept == 50000u + 99u * 47000u);
        a.host_us = UINT64_MAX - 10u;                                               /* no wrap near the end */
        CHECK(sl_advance_deadline(a, UINT64_MAX - 10u, a.units, a.units + 60u) == UINT64_MAX);
    }
    {   /* the pump model for 8 hours of virtual time: the game's render period (0x10AEF0 / 65536 = 16.683350 ms,
         * its 48.16 rounding of 1/59.94) is 1.66e-5 ms longer than an NTSC vblank, so every ~1.0e6 renders (about
         * 4 h 45 min) its render grid falls a vblank behind; the floor's lead reaches two vblanks there and that
         * vblank passes with no present (as on the console: no new frame for it). At most one such vblank in 4 h. */
        const uint64_t Q = 0x320000u, P = 0x10AEF0u, H4 = 4u * 3600u * 1000u;
        uint64_t D = 0, R = 0, hist[2] = { 0, 0 }, now, vb = 0, flo = 0, renders = 0, extra = 0, last_ms = 0;
        unsigned idx = 0;
        long spins = 0, close = 0;
        while ((D >> 16) < 8u * 3600u * 1000u) {
            int did = 0;
            now = sl_units_ms(sl_units_now(vb, flo)) << 16;
            if (!(D > now)) {
                D += Q;
                idx ^= 1;
                hist[idx] = D;
                did = 1;
            }
            if (D < now)
                D = now;
            if (!(R + P > D)) {
                R += P;
                if (R < hist[idx ^ 1])
                    R = hist[idx ^ 1];
                renders++;
                vb += 1;
                did = 1;
            }
            if (!did && !sl_advance(&vb, &flo, sl_ms_units(D >> 16)))
                spins++;
            if (vb - renders > extra) {
                extra = vb - renders;
                close += (D >> 16) - last_ms < H4;
                last_ms = D >> 16;
            }
        }
        CHECK(spins == 0 && extra >= 1 && extra <= 2 && close == 0);
    }
    if (fails)
        return 1;
    printf("fo1_lock ok\n");
    return 0;
}
