/* SPDX-License-Identifier: MIT */
/* Copyright (c) 2026 sanyokkua and contributors. MIT License (see LICENSES/MIT.txt). */
/* The step lock's frame sites (steplock.c): a site of 0 in the title's table means "no such site". A title that counts
 * its Swaps (swap_frames) has none, and its hook may pass timer_caller 0: that read is no frame. Counted as one, each
 * timer read moved the lock a vblank, and the game ran as many times too fast as it reads its timer a pass. */
#define OVERLAY_PREFIX "TEST"
#include "../src/common/steplock.c"

enum { TICK = 0x1000, RACE = 0x2000, OTHER = 0x3000 };
const StepLockAddrs game_steplock_addrs = {
    .qpc_tick_ret = TICK, .race_site = RACE, .swap_frames = 1,      /* gui_site: none */
};

ptrdiff_t g_xbox_mem_offset;
__thread uint64_t (*xbox_tsc_source)(void);
uint64_t xbox_ReadTimeStampCounter(void) { return 1000; }
int xbox_gil_suspend(void) { return 0; }
void xbox_gil_resume(int depth) { (void)depth; }
void xdk_d3d_shot(const char *stem) { (void)stem; }

static int fails;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

int main(void)
{
    uint64_t first, t;
    int i;

    unsetenv("TEST_STEPLOCK");
    CHECK(sl_lock_qpc(TICK, 0, &first));
    for (i = 0; i < 9; i++)
        CHECK(sl_lock_qpc(TICK, 0, &t));
    CHECK(sl_lock_vblanks() == 0 && t == first);      /* caller 0: the lock owns the read, no frame */
    CHECK(sl_swap_count() == 0);
    CHECK(sl_lock_qpc(TICK, OTHER, &t));
    CHECK(sl_lock_vblanks() == 0);
    sl_lock_swap();                                   /* the title's frame */
    CHECK(sl_lock_vblanks() == 1);
    CHECK(sl_lock_qpc(TICK, 0, &t));
    CHECK(sl_lock_vblanks() == 1 && t > first);
    CHECK(sl_lock_qpc(TICK, RACE, &t));               /* a site the table does name still counts */
    CHECK(sl_lock_vblanks() == 2 && sl_swap_count() == 2);
    if (fails) { fprintf(stderr, "%d failure(s)\n", fails); return 1; }
    puts("steplock_site: ok");
    return 0;
}
