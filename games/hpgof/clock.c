/* SPDX-License-Identifier: MIT */
/* Copyright (c) 2026 sanyokkua and contributors. MIT License (see LICENSES/MIT.txt).
 *
 * clock.c -- the step lock's hooks for Harry Potter and the Goblet of Fire (engine/src/common/steplock.c, the shared
 * virtual millisecond clock).
 *
 * The overrides that call these are in hooks.c (the lifter takes overrides from hooks.c only).
 *
 * How the title keeps time (static analysis, notes R1 and the S5 fact sheet):
 * - The main loop 0x13D91 calls 0x9AB30 forever with no sleep and no vblank wait: the loader steps (0xCDB00), then the
 *   clock pump 0x48870. The pump reads whole milliseconds through 0x486F0 (GetTickCount 0xF43B2 minus a set-once
 *   epoch [0x343508], as 48.16 fixed point) and runs at most one 50 ms gameplay tick and one render per pass. A
 *   render is due when R + P <= D (R the render time [0x343550], P = 1/59.94 s [0x343538], D the tick deadline
 *   [0x343558]); only the tick waits for time. A late pass sets D = now: missed ticks are dropped, never caught up.
 * - The Havok world step 0x217D90 always gets 0.05 s from the physics manager 0x31F80: the simulation is fixed.
 *   Only the moment a tick is admitted follows the clock.
 *
 * With the lock (sl_lock_on()):
 * - Time moves one NTSC vblank (1001/60 ms) per present of the game's frame end 0xA7980 called from its render at
 *   0xA1149 (return 0xA114E). Its other callers (the loading screen, return 0xD04A1; device set-up) present untimed.
 * - GetTickCount answers lock time where it decides game state: the pump (0x486F0 called from 0x48878, return
 *   0x4887D) and the Apt UI natives (0x486C0 from 0x6AAB8 and 0x6ABAA, returns 0x6AABD, 0x6ABAF). Every other caller
 *   reads the host: the loading screen gates its draws on 33 real ms and only uses its own differences; the audio
 *   threads pace themselves. Both helpers share the epoch, so lock time is answered on the host's scale:
 *   s_tick_base + sl_lock_ms(), with s_tick_base taken from the host at the first locked read.
 * - A pass with no tick and no render presents nothing, so time would never move again (the pump spins: notes S5
 *   section 3). After such a pass the lock advances to D, the moment the console's spin would have ended, and the
 *   host sleeps until then. Not while a load is queued ([0x422634], the loader 0xCDB00 runs up to 4 steps a pass):
 *   on the console the spin gives the loader thousands of passes per tick, so the passes spin here too and the load
 *   runs at the host's pace; lock time then waits for the load (loading screen presents are untimed), and the ticks
 *   go on when the queue is empty.
 * - The 100 Hz counters [0x438BA8] (movie clock, EA audio ms, pad time stamps) and [0x438BAC] (the owner-thread
 *   service table) follow the lock: floor(t * 100) from their value at the take-over. The timer thread 0x1D4B8B that
 *   adds 1 to each every 10 ms is parked in its wait while the lock is on (its callback slots are never written).
 * - The VP6 player's busy wait 0x6BFA8..0x6BFC1 polls the movie clock inside one pass. Each of its polls (the service
 *   call at 0x6BFB3, return 0x6BFB8) advances the lock to the next 100 Hz tick, so a movie frame comes due on lock
 *   time and the host sleeps as long as the console would have waited.
 * - The AudioSequencer's TSC reads (0x48C80 reset, 0x48FF0 accumulate and test the end, 0x49060 pause/resume) read
 *   the lock's 733.33 MHz counter: a sequence's end decides on which tick a scripted entity changes state. */
#define RECOMP_GENERATED_CODE 1
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "recomp_funcs.h"
#include "common/steplock.h"
#include "clock.h"
#include "pad2_logic.h"

/* ---- addresses ---------------------------------------------------------------------------------------------------- */
#define EPOCH        0x00343508u   /* GetTickCount at the first read (both helpers) */
#define EPOCH_SET    0x0034350Cu   /* byte: the epoch is set */
#define PUMP_D       0x00343558u   /* tick deadline D, 48.16 ms (low word, high word) */
#define PUMP_R       0x00343550u   /* render time R, 48.16 ms */
#define LOAD_QUEUE   0x00422634u   /* the loader's queue head (0 = nothing to load) */
#define GAME_MGR     0x00338A60u   /* the game manager; its state at +8 (4 paused, 6 running, 7..10 and 12 loading) */
#define TICKS        0x0037C618u   /* gameplay ticks run */
#define HZ100_A      0x00438BA8u   /* 100 Hz counter A (getter 0x1D4E1C) */
#define HZ100_B      0x00438BACu   /* 100 Hz counter B (service table due times) */
#define RNG_A        0x00338A54u   /* gameplay generator object (Park-Miller 0xFD530) */
#define RNG_D        0x0043BB24u   /* audio LCG */
#define HAVOK_MGR    0x0033E634u   /* the physics manager; its Havok world at +8 */

#define RET_PUMP_MS  0x0004887Du   /* 0x486F0 from the pump */
#define RET_APT_ATT  0x0006AABDu   /* 0x486C0 from AptExtSCUBI Attach */
#define RET_APT_UPD  0x0006ABAFu   /* 0x486C0 from AptExtSCUBI Update */
#define RET_MS_GTC   0x000486F5u   /* GetTickCount inside 0x486F0 */
#define RET_APT_GTC  0x000486C5u   /* GetTickCount inside 0x486C0 */
#define RET_FRAME    0x000A114Eu   /* frame end 0xA7980 from the game's render */
#define RET_T100     0x001D4B9Cu   /* the 100 Hz thread's timer wait */
#define RET_VP6_POLL 0x0006BFB8u   /* the service pump from the VP6 busy wait */

int  xbox_gil_suspend(void);          /* the kernel's guest lock (xboxrecomp) */
void xbox_gil_resume(int depth);

static uint64_t mem64(uint32_t va) { return (uint64_t)MEM32(va + 4) << 32 | MEM32(va); }

/* ---- the game thread ---------------------------------------------------------------------------------------------- */
static pthread_t s_game;
static int s_game_set;

static int on_game_thread(void) { return s_game_set && pthread_equal(pthread_self(), s_game); }

/* ---- GetTickCount ------------------------------------------------------------------------------------------------- */
static int s_tick_based;
static uint32_t s_tick_base;   /* host GetTickCount - lock ms at the first locked read */
static void clock_probe(uint32_t host_ms);   /* HPGOF_CLOCK_PROBE, below */

/* GetTickCount for a read made at return `ret` inside a helper called from `outer`; `host` is the real value. */
uint32_t hpgof_tick_count(uint32_t ret, uint32_t outer, uint32_t host)
{
    if (ret == RET_MS_GTC && outer == RET_PUMP_MS)
        clock_probe(host);
    int locked = (ret == RET_MS_GTC && outer == RET_PUMP_MS) ||
                 (ret == RET_APT_GTC && (outer == RET_APT_ATT || outer == RET_APT_UPD));
    if (!locked || !sl_lock_on() || !on_game_thread())
        return host;
    if (!s_tick_based) {
        s_tick_base = host - (uint32_t)sl_lock_ms();
        s_tick_based = 1;
    }
    return s_tick_base + (uint32_t)sl_lock_ms();
}

/* ---- the 100 Hz counters ------------------------------------------------------------------------------------------ */
static int s_hz_based;
static uint32_t s_a0, s_b0;   /* each counter minus the lock's 100 Hz ticks at the take-over */

void hpgof_sync_100hz(void)
{
    if (!sl_lock_on() || (!s_hz_based && !on_game_thread()))   /* the take-over is on the game thread */
        return;
    uint32_t t = (uint32_t)sl_lock_ticks(100);
    if (!s_hz_based) {
        s_a0 = MEM32(HZ100_A) - t;
        s_b0 = MEM32(HZ100_B) - t;
        s_hz_based = 1;
    }
    MEM32(HZ100_A) = s_a0 + t;
    MEM32(HZ100_B) = s_b0 + t;
}

/* The timer thread's wait: parked while the lock is on (returns 1: the caller must not run the wait). */
int hpgof_park_timer_thread(uint32_t ret)
{
    if (ret != RET_T100 || !sl_lock_on())
        return 0;
    int depth = xbox_gil_suspend();
    struct timespec ts = {0, 50 * 1000 * 1000};
    while (sl_lock_on())   /* the lock is on for the whole run: this thread waits for good */
        nanosleep(&ts, 0);
    xbox_gil_resume(depth);
    return 0;              /* the lock went off: run the wait as usual */
}

/* The service pump 0x1D4D95: the VP6 wait's poll moves the lock to the next 100 Hz tick; every call sees B now. */
void hpgof_service_pump(uint32_t ret)
{
    if (!sl_lock_on() || !on_game_thread())
        return;
    if (ret == RET_VP6_POLL)
        sl_lock_advance_to_tick(100, sl_lock_ticks(100) + 1);
    hpgof_sync_100hz();
}

/* ---- HPGOF_LOAD_STATS=1: where the load queue is busy ---------------------------------------------------------------
 * Per pass with a load queued: whether the pass before presented a timed frame (gameplay drawn) or not (a loading
 * screen, a movie), and the game state. A line on every change of that pair and every 600 passes with a load queued;
 * the totals at each line. The question (G2): does the queue ever stream while the game plays? */
static int s_stats = -1;
static int s_last_timed;                      /* the last pass's present was the game's frame */
static unsigned long s_q_play, s_q_other, s_passes;

static void load_stats(void)
{
    static int last_key = -1;
    static unsigned long since;
    if (s_stats < 0) {
        const char *e = getenv("HPGOF_LOAD_STATS");
        s_stats = e && *e == '1';
    }
    s_passes++;
    if (!s_stats || !MEM32(LOAD_QUEUE))
        return;
    uint32_t mgr = MEM32(GAME_MGR), state = mgr ? MEM32(mgr + 8) : 0xFFFFFFFFu;
    int key = (int)(state & 0xFF) << 1 | s_last_timed;
    if (s_last_timed)
        s_q_play++;
    else
        s_q_other++;
    if (key != last_key || ++since >= 600) {
        fprintf(stderr, "[loads] pass %lu: queue busy, state %u, %s; busy passes timed %lu, untimed %lu, lock ms %llu\n",
                s_passes, state, s_last_timed ? "after a timed frame" : "no timed frame", s_q_play, s_q_other,
                (unsigned long long)sl_lock_ms());
        last_key = key;
        since = 0;
    }
}

/* ---- HPGOF_CLOCK_PROBE=1: the lock against the pump, every 2 host seconds ---------------------------------------- */
static unsigned long s_timed, s_untimed, s_advances, s_nothing, s_pumps;
static uint32_t s_last_host_ms;

static void clock_probe(uint32_t host_ms)
{
    static int on = -1;
    if (on < 0) {
        const char *e = getenv("HPGOF_CLOCK_PROBE");
        on = e && *e == '1';
    }
    if (!on || host_ms - s_last_host_ms < 2000)
        return;
    s_last_host_ms = host_ms;
    fprintf(stderr, "[clock] host %u ms: ticks %u lock %llu ms (on %d) D %llu R %llu epoch %u base %u | pumps %lu "
            "timed %lu untimed %lu nothing-due %lu advances %lu queue %08x\n", host_ms, MEM32(TICKS),
            (unsigned long long)sl_lock_ms(), sl_lock_on(), (unsigned long long)(mem64(PUMP_D) >> 16),
            (unsigned long long)(mem64(PUMP_R) >> 16), MEM32(EPOCH), s_tick_base, s_pumps, s_timed, s_untimed,
            s_nothing, s_advances, MEM32(LOAD_QUEUE));
}

/* ---- the pump ----------------------------------------------------------------------------------------------------- */
static uint64_t s_d, s_r;

/* A level load begins when the game state goes from anything else into a loading state (7..10, 12): the race start of
 * the step lock's proof tools (step log, pad record and replay by pad reads) and the seed point (<P>_SEED). */
static int is_loading(uint32_t st) { return (st >= 7 && st <= 10) || st == 12; }

static long s_level;          /* level starts so far, as the step lock counts them */
static uint32_t s_level_t0;   /* the gameplay ticks run at the last one */

static void level_watch(void)
{
    static uint32_t last = 0xFFFFFFFFu;
    uint32_t mgr = MEM32(GAME_MGR), st = mgr ? MEM32(mgr + 8) : 0xFFFFFFFFu;
    if (st == last)
        return;
    if (is_loading(st) && !is_loading(last)) {
        fprintf(stderr, "[lock] level load (state %u -> %u): a race start\n", last, st);
        sl_race_start();
        sl_race_load();
        s_level++;
        s_level_t0 = MEM32(TICKS);
    }
    last = st;
}

/* HPGOF_PAD2_STEPS (pad2_logic.h; a proof tool, off unless set): controller 2 by game time, counted in gameplay ticks of
 * 50 ms (by vblanks a press could fall before a tick in one run and after it in the next). The pad itself must be there:
 * RECOMP_PAD2_SCRIPT="0:a:1" plugs one in. Read and written on the game's thread, as pad 1's tools. */
void hpgof_pad2(uint32_t state)
{
    static P2Step steps[P2_MAX];
    static int n = -2;
    static uint32_t packet = 0x50000000u;
    static uint8_t last[18];
    uint8_t *x = (uint8_t *)XBOX_PTR(state + 4), pad[18];

    if (n == -2) {
        const char *e = getenv("HPGOF_PAD2_STEPS");
        n = e && *e ? p2_parse(e, steps) : 0;
        if (e && *e)
            fprintf(stderr, n < 0 ? "[pad2] HPGOF_PAD2_STEPS has an error: not used\n" : "[pad2] script with %d step(s)\n", n);
    }
    if (n <= 0)
        return;
    p2_pad(steps, n, s_level, (long)(MEM32(TICKS) - s_level_t0) * 50, pad);
    if (memcmp(pad, last, sizeof pad)) {
        memcpy(last, pad, sizeof pad);
        packet++;
    }
    memcpy(x, pad, sizeof pad);
    MEM32(state) = packet;
}

void hpgof_pump_enter(void)
{
    if (!s_game_set) {
        s_game = pthread_self();
        s_game_set = 1;
    }
    s_pumps++;
    level_watch();
    hpgof_sync_100hz();
    load_stats();
    s_d = mem64(PUMP_D);
    s_r = mem64(PUMP_R);
}

/* After the pump: a pass that ran no tick (D unchanged) and no render (R unchanged) moves the lock to D. D is whole
 * milliseconds after the epoch on the host's GetTickCount scale (the epoch is a GetTickCount value). */
void hpgof_pump_leave(void)
{
    if (!sl_lock_on() || !s_tick_based || !MEM8(EPOCH_SET) || MEM32(LOAD_QUEUE))
        return;
    uint64_t d = mem64(PUMP_D);
    if (d != s_d || mem64(PUMP_R) != s_r)
        return;
    s_nothing++;
    uint32_t d_ms = (uint32_t)(d >> 16);
    uint64_t now = sl_lock_ms();
    int32_t ahead = (int32_t)(MEM32(EPOCH) + d_ms - s_tick_base - (uint32_t)now);   /* GetTickCount's 32-bit scale */
    if (ahead > 0)
        s_advances += sl_lock_advance_to_ms(now + (uint32_t)ahead);
}

/* ---- presents ----------------------------------------------------------------------------------------------------- */
static int s_in_frame;   /* the frame end called from the game's render */
static int s_swapped;

void hpgof_frame_end_enter(uint32_t ret) { s_in_frame = ret == RET_FRAME; s_swapped = 0; }
/* Before the lifted Swap the frame's end is reported with the fence this Swap will write; sl_lock_swap* comes only
 * after it and does not repeat it. */
void hpgof_swap(void) { s_swapped = 1; sl_frame_end(); }

void hpgof_frame_end_leave(void)
{
    if (s_swapped)
        s_last_timed = s_in_frame;
    if (s_swapped) {
        if (s_in_frame)
            s_timed++, sl_lock_swap();
        else
            s_untimed++, sl_lock_swap_untimed();
    }
    s_in_frame = s_swapped = 0;
}

/* ---- step log ----------------------------------------------------------------------------------------------------- */
/* One line per gameplay tick (after the Havok world step): the tick, RNG A's two words (object +0, +4), the audio LCG,
 * then the Havok world: active and inactive island counts, the bodies seen and an FNV-1a hash of every body's motion
 * position (+0x40), linear (+0xD0) and angular (+0xE0) velocity, 12 bytes each; then the first three bodies' address and
 * position. Layout (disassembly): world [[0x33E634]+8]; islands at world +0x38/+0x3C (active: data, size) and
 * +0x44/+0x48 (inactive); an island's entities at +0x34/+0x38; an entity's motion pointer at +0x50. The first bodies are logged by motion address. */
static uint32_t fnv_bytes(uint32_t h, uint32_t va, unsigned n)
{
    for (unsigned i = 0; i < n; i++)
        h = (h ^ MEM8(va + i)) * 16777619u;
    return h;
}

static void havok_fields(FILE *log)
{
    uint32_t mgr = MEM32(HAVOK_MGR), world = mgr ? MEM32(mgr + 8) : 0;
    uint32_t h = 2166136261u, bodies = 0, first[3] = {0}, counts[2] = {0};
    if (!world) {
        fprintf(log, " hk-");
        return;
    }
    for (int list = 0; list < 2; list++) {
        uint32_t data = MEM32(world + (list ? 0x44 : 0x38)), n = MEM32(world + (list ? 0x48 : 0x3C));
        counts[list] = n;
        for (uint32_t i = 0; data && i < n && i < 4096; i++) {
            uint32_t isl = MEM32(data + 4 * i), ents = isl ? MEM32(isl + 0x34) : 0, ne = isl ? MEM32(isl + 0x38) : 0;
            for (uint32_t k = 0; ents && k < ne && k < 4096; k++) {
                uint32_t ent = MEM32(ents + 4 * k), mo = ent ? MEM32(ent + 0x50) : 0;
                if (!mo)
                    continue;
                h = fnv_bytes(h, mo + 0x40, 12);
                h = fnv_bytes(h, mo + 0xD0, 12);
                h = fnv_bytes(h, mo + 0xE0, 12);
                if (bodies < 3)
                    first[bodies] = mo;
                bodies++;
            }
        }
    }
    fprintf(log, " hk%u/%u n%u %08x", counts[0], counts[1], bodies, h);
    for (unsigned i = 0; i < 3 && i < bodies; i++)
        fprintf(log, " %08x:%08x,%08x,%08x", first[i], MEM32(first[i] + 0x40), MEM32(first[i] + 0x44), MEM32(first[i] + 0x48));
}

static void hpgof_step_fields(FILE *log)
{
    uint32_t a = MEM32(RNG_A);
    fprintf(log, "T%u rngA%08x,%08x c100 %u,%u", MEM32(TICKS), a ? MEM32(a) : 0, a ? MEM32(a + 4) : 0, MEM32(HZ100_A),
            MEM32(HZ100_B));
    havok_fields(log);
    /* Behind the first '|', where runs are not compared: only the sound library reads RNG D (four functions, 0x255690 to
     * 0x25EA80), and it paces itself by the host's clock. A replay draws the same numbers, some a few ticks earlier or later. */
    fprintf(log, " | rngD%08x", MEM32(RNG_D));
}

/* <P>_SEED at a level load: RNG A's two words (the seed and its complement; Park-Miller needs non-zero) and the audio
 * LCG. The Apt MT19937 (front-end animation) is left alone. The 100 Hz counters [0x438BA8]/[0x438BAC] count 5 a world
 * step under the lock, but start each level 1-3 apart between runs: the WB logo movie runs at its own 25 fps beside the
 * ticks (with HPGOF_SKIP_LOGOS=1 they are equal). The fire and particle animation follows them (campsite shots
 * 2026-12-22: runs with equal counters differ by under 1% of pixels, runs 1-3 apart by about 30%). They go forward to
 * the next multiple of 1000 (at most 10 s, during the load), so every seeded run starts the level from the same count. */
static void hpgof_seed(uint32_t seed)
{
    uint32_t a = MEM32(RNG_A);
    if (a) {
        MEM32(a) = seed ? seed : 1;
        MEM32(a + 4) = ~seed ? ~seed : 1;
    }
    MEM32(RNG_D) = seed;
    if (s_hz_based) {                 /* the counters follow the lock: move their bases */
        s_a0 += (MEM32(HZ100_A) / 1000u + 1u) * 1000u - MEM32(HZ100_A);
        s_b0 += (MEM32(HZ100_B) / 1000u + 1u) * 1000u - MEM32(HZ100_B);
        hpgof_sync_100hz();
    }
}

const StepLockAddrs game_steplock_addrs = {
    .present_word = 0,   /* one vblank per present: the title presents at interval 1 */
    .locked_rate = 61, .swap_frames = 1, .pace_ntsc = 1, .pad_by_poll = 1,
    .step_fields = hpgof_step_fields,
    .seed = hpgof_seed,
};
