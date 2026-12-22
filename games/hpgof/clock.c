/* SPDX-License-Identifier: MIT */
/* Copyright (c) 2026 sanyokkua and contributors. MIT License (see LICENSES/MIT.txt).
 *
 * clock.c -- the step lock's hooks for Harry Potter and the Goblet of Fire (engine/src/common/steplock.c, the shared
 * virtual millisecond clock).
 *
 * DRAFT (2026-12-22): written against the S5 API before it landed; not in game.cmake and not built. The overrides at
 * the end move into hooks.c with the series (the lifter takes overrides from hooks.c only), and game.c's pass-through
 * game_steplock_vblank/flip/on go (steplock.c has them).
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
 *   section 3). After such a pass the lock advances to D, the moment the console's spin would have ended.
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
#include <time.h>
#include "recomp_funcs.h"
#include "common/steplock.h"
#include "clock.h"

/* ---- addresses ---------------------------------------------------------------------------------------------------- */
#define EPOCH        0x00343508u   /* GetTickCount at the first read (both helpers) */
#define EPOCH_SET    0x0034350Cu   /* byte: the epoch is set */
#define PUMP_D       0x00343558u   /* tick deadline D, 48.16 ms (low word, high word) */
#define PUMP_R       0x00343550u   /* render time R, 48.16 ms */
#define TICKS        0x0037C618u   /* gameplay ticks run */
#define HZ100_A      0x00438BA8u   /* 100 Hz counter A (getter 0x1D4E1C) */
#define HZ100_B      0x00438BACu   /* 100 Hz counter B (service table due times) */
#define RNG_A        0x00338A54u   /* gameplay generator object (Park-Miller 0xFD530) */
#define RNG_D        0x0043BB24u   /* audio LCG */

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

/* GetTickCount for a read made at return `ret` inside a helper called from `outer`; `host` is the real value. */
uint32_t hpgof_tick_count(uint32_t ret, uint32_t outer, uint32_t host)
{
    int locked = (ret == RET_MS_GTC && outer == RET_PUMP_MS) ||
                 (ret == RET_APT_GTC && (outer == RET_APT_ATT || outer == RET_APT_UPD));
    if (!locked || !sl_lock_on() || !on_game_thread())
        return host;
    if (!s_tick_based) {
        s_tick_base = host - sl_lock_ms();
        s_tick_based = 1;
    }
    return s_tick_base + sl_lock_ms();
}

/* ---- the 100 Hz counters ------------------------------------------------------------------------------------------ */
static int s_hz_based;
static uint32_t s_a0, s_b0;   /* each counter minus the lock's 100 Hz ticks at the take-over */

void hpgof_sync_100hz(void)
{
    if (!sl_lock_on() || (!s_hz_based && !on_game_thread()))   /* the take-over is on the game thread */
        return;
    uint32_t t = sl_lock_ticks(100);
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

/* ---- the pump ----------------------------------------------------------------------------------------------------- */
static uint64_t s_d, s_r;

void hpgof_pump_enter(void)
{
    if (!s_game_set) {
        s_game = pthread_self();
        s_game_set = 1;
    }
    hpgof_sync_100hz();
    s_d = mem64(PUMP_D);
    s_r = mem64(PUMP_R);
}

/* After the pump: a pass that ran no tick (D unchanged) and no render (R unchanged) moves the lock to D. D is whole
 * milliseconds after the epoch on the host's GetTickCount scale (the epoch is a GetTickCount value). */
void hpgof_pump_leave(void)
{
    if (!sl_lock_on() || !s_tick_based || !MEM8(EPOCH_SET))
        return;
    uint64_t d = mem64(PUMP_D);
    if (d != s_d || mem64(PUMP_R) != s_r)
        return;
    uint32_t d_ms = (uint32_t)(d >> 16);
    uint32_t target = MEM32(EPOCH) + d_ms - s_tick_base;   /* lock ms; wraps like GetTickCount */
    if ((int32_t)(target - sl_lock_ms()) > 0)
        sl_lock_advance_to_ms(target);
}

/* ---- presents ----------------------------------------------------------------------------------------------------- */
static int s_in_frame;   /* the frame end called from the game's render */
static int s_swapped;

void hpgof_frame_end_enter(uint32_t ret) { s_in_frame = ret == RET_FRAME; s_swapped = 0; }
void hpgof_swap(void) { s_swapped = 1; }

void hpgof_frame_end_leave(void)
{
    if (s_swapped) {
        if (s_in_frame)
            sl_lock_swap();
        else
            sl_lock_swap_untimed();
    }
    s_in_frame = s_swapped = 0;
}

/* ---- step log ----------------------------------------------------------------------------------------------------- */
/* Tick, RNG A's two stream words (object +0, +4: phase 0 probe), the audio LCG. Havok bodies (world [[0x33E634]+8], islands, entities) come in phase 4. */
static void hpgof_step_fields(FILE *log)
{
    uint32_t a = MEM32(RNG_A);
    fprintf(log, "T%u rngA%08x,%08x rngD%08x", MEM32(TICKS), a ? MEM32(a) : 0, a ? MEM32(a + 4) : 0, MEM32(RNG_D));
}

const StepLockAddrs game_steplock_addrs = {
    .present_word = 0,   /* one vblank per present: the title presents at interval 1 */
    .locked_rate = 61, .swap_frames = 1, .pace_ntsc = 1, .pad_by_poll = 1,
    .step_fields = hpgof_step_fields,
};

/* ==== overrides: move into hooks.c with the series ===================================================================

extern void sub_000F43B2_gen(void);   // GetTickCount
void sub_000F43B2(void)
{
    sub_000F43B2_gen();
    eax = hpgof_tick_count(MEM32(esp), MEM32(esp + 4), eax);
}

extern void sub_00048870_gen(void);   // the clock pump
void sub_00048870(void) { hpgof_pump_enter(); sub_00048870_gen(); hpgof_pump_leave(); }

extern void sub_000A7980_gen(void);   // the frame end (draw end, present)
void sub_000A7980(void) { hpgof_frame_end_enter(MEM32(esp)); sub_000A7980_gen(); hpgof_frame_end_leave(); }

extern void sub_00297DF0_gen(void);   // D3D Swap
void sub_00297DF0(void) { hpgof_swap(); sub_00297DF0_gen(); }

extern void sub_000F7E66_gen(void);   // XAPI WaitForSingleObject
void sub_000F7E66(void) { if (!hpgof_park_timer_thread(MEM32(esp))) sub_000F7E66_gen(); }

extern void sub_001D4D95_gen(void);   // the owner thread's service pump
void sub_001D4D95(void) { hpgof_service_pump(MEM32(esp)); sub_001D4D95_gen(); }

extern void sub_001D4E1C_gen(void);   // 100 Hz counter A getter
void sub_001D4E1C(void) { hpgof_sync_100hz(); sub_001D4E1C_gen(); }

extern void sub_00048C80_gen(void), sub_00048FF0_gen(void), sub_00049060_gen(void);   // AudioSequencer TSC
void sub_00048C80(void) { sl_lock_tsc_call(sub_00048C80_gen); }
void sub_00048FF0(void) { sl_lock_tsc_call(sub_00048FF0_gen); }
void sub_00049060(void) { sl_lock_tsc_call(sub_00049060_gen); }

==================================================================================================================== */
