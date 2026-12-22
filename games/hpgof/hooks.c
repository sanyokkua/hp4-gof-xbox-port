/* SPDX-License-Identifier: MIT */
/* Copyright (c) 2026 sanyokkua and contributors. MIT License (see LICENSES/MIT.txt).
 *
 * hooks.c -- Harry Potter and the Goblet of Fire's overrides of lifted functions. engine/tools/regen.sh passes this
 * file to the lifter: a `void sub_XXXXXXXX(void)` here replaces the lifted function, `extern void
 * sub_XXXXXXXX_gen(void);` keeps the lifted body under that name so a wrapper can call it. */
#define RECOMP_GENERATED_CODE 1   /* the register names (eax, esp, ...) */
#include <stdio.h>
#include "recomp_funcs.h"
#include "xdk/xdk_hooks.h"
#include "common/steplock.h"
#include "clock.h"
#include "pause.h"
#include "view.h"
#include "tweaks.h"

/* ---- XDK library (bodies in engine/src/xdk) ----------------------------------------------------------------------
 * The title is built with XDK 5849, the version the bodies were written for. Each address was found with
 * tools/sigmatch.py from the FlatOut XBE (5849; one match each) and compared instruction by instruction with
 * FlatOut's, absolute addresses masked: the same code (2026-12-22). The C runtime's memmove is linked twice (0x276A70,
 * called directly; 0x279710, reached through the CPU-dispatch pointer at 0x329D80). The AC'97 reset's return offsets
 * were read at its calls: lock 0x2B1BCA (+0x14), re-arm 0x2B1C1D (+0x67), unlock 0x2B1C25 (+0x6F). */
extern void sub_0029A840_gen(void);   /* D3D: wait for a fence (D3D_BlockOnTime) */
extern void sub_002A2190_gen(void);   /* D3D: vblank handler */
extern void sub_002A2700_gen(void);   /* D3D: PGRAPH software-method handler */
extern void sub_002A01D6_gen(void);   /* D3D: load the DAC palette (SetGammaRamp 0x297FA0 and the vblank's deferred load) */
extern void sub_002AC1C2_gen(void);   /* DirectSound: post a command to the DSP */

static const XdkAddrs k_xdk = {
    .d3d_device_ptr = 0x002A6CC8u,
    .ac97_nabm_table = 0x002B2808u,
    .ds_lock = sub_002A9D30,
    .ds_unlock = sub_002A9D52,
    .ac97_rearm = sub_002B19C5,
    .ac97_reset_va = 0x002B1BBBu,
    .ac97_ret_lock = 0x14, .ac97_ret_rearm = 0x67, .ac97_ret_unlock = 0x6F,
};

void sub_00276A70(void) { xdk_memmove_cdecl(); }   /* the C runtime's memmove (memcpy is the same code) */
void sub_00279710(void) { xdk_memmove_cdecl(); }   /* its second copy */
void sub_0029A840(void) { xdk_d3d_fence(&k_xdk, sub_0029A840_gen); }
void sub_002A2190(void) { xdk_d3d_vblank(sub_002A2190_gen); }
void sub_002A2700(void) { xdk_d3d_pgraph(sub_002A2700_gen); }
void sub_002A01D6(void) { xdk_d3d_dac_palette(sub_002A01D6_gen); }
void sub_002AC1C2(void) { xdk_dsound_dsp_post(sub_002AC1C2_gen); }
void sub_002B1BBB(void) { xdk_ac97_reset(&k_xdk); }

/* ---- the TV's shape ------------------------------------------------------------------------------------------------
 * XGetVideoFlags (no arguments; its only caller is 0xA3EE7): the title is told it has a 4:3 TV. Its own 16:9 mode
 * only asks D3D for a widescreen display and draws the same 4:3 view, which a 16:9 screen then stretches (shots at
 * the title, 2026-12-22); the Picture row widens the view in the renderer instead (later phase). */
extern void sub_000F4929_gen(void);
void sub_000F4929(void)
{
    sub_000F4929_gen();
    eax &= ~0x01u;
}

/* Guest addresses the game's own C code answers for indirect calls (none). */
recomp_func_t recomp_lookup_manual(uint32_t va)
{
    (void)va;
    return (recomp_func_t)0;
}

/* ---- XAPI 0xFA9F0 (stdcall, 2 args; from 0xF7291 and 0xFA9E6) ------------------------------------------------------
 * Writes a code-segment descriptor into the GDT (sgdt; cli; two xchg at [gdt+8], [gdt+0xC]; sti) and reloads CS with
 * a far jump. The host has no GDT and the lifter leaves sgdt out, so the two writes would land at the second
 * argument's value. Nothing on the host needs the descriptor: say once that it was called, return 0 (no old
 * descriptor) and pop the return address and both arguments (ret 8). Not reached in the 0.1.0 runs. */
void sub_000FA9F0(void)
{
    static int said;
    if (!said) {
        said = 1;
        fprintf(stderr, "[hpgof] XAPI GDT descriptor write 0xFA9F0 called from 0x%08X: skipped\n", MEM32(esp));
    }
    eax = 0;
    esp += 12;
}

/* ---- the step lock (clock.c, engine/src/common/steplock.c) -------------------------------------------------------
 * GetTickCount is the first instruction of both millisecond helpers (0x486F0, 0x486C0), so [esp] is the helper and
 * [esp + 4] its caller: clock.c answers lock time for the pump and the Apt UI only. */
extern void sub_000F43B2_gen(void);   /* GetTickCount */
void sub_000F43B2(void)
{
    uint32_t ret = MEM32(esp), outer = MEM32(esp + 4);   /* before the body: its ret pops the return address */
    sub_000F43B2_gen();
    eax = hpgof_tick_count(ret, outer, eax);
}

extern void sub_00048870_gen(void);   /* the clock pump */
void sub_00048870(void) { hpgof_pump_enter(); sub_00048870_gen(); hpgof_pump_leave(); }

extern void sub_000A7980_gen(void);   /* the frame end (draw end, present) */
void sub_000A7980(void) { hpgof_frame_end_enter(MEM32(esp)); sub_000A7980_gen(); hpgof_frame_end_leave(); }

extern void sub_00297DF0_gen(void);   /* D3D Swap */
void sub_00297DF0(void) { hpgof_swap(); sub_00297DF0_gen(); }

extern void sub_000F7E66_gen(void);   /* XAPI WaitForSingleObject */
void sub_000F7E66(void) { if (!hpgof_park_timer_thread(MEM32(esp))) sub_000F7E66_gen(); }

extern void sub_001D4D95_gen(void);   /* the owner thread's service pump */
void sub_001D4D95(void) { hpgof_service_pump(MEM32(esp)); sub_001D4D95_gen(); }

extern void sub_001D4E1C_gen(void);   /* 100 Hz counter A getter */
void sub_001D4E1C(void) { hpgof_sync_100hz(); sub_001D4E1C_gen(); }

/* AudioSequencer TSC reads (reset, accumulate and test the end, pause/resume) */
extern void sub_00048C80_gen(void);
extern void sub_00048FF0_gen(void);
extern void sub_00049060_gen(void);
void sub_00048C80(void) { sl_lock_tsc_call(sub_00048C80_gen); }
void sub_00048FF0(void) { sl_lock_tsc_call(sub_00048FF0_gen); }
void sub_00049060(void) { sl_lock_tsc_call(sub_00049060_gen); }

/* XGetDevices (stdcall: device type). The pad manager's call (return 0x1D9E01) stores the result at 0x439C64,
 * which nothing reads: a pad enumerated before it was never opened (xdk/xapi_devices.h). The other caller uses its result. */
extern void sub_002B409D_gen(void);
void sub_002B409D(void)
{
    if (MEM32(esp) == 0x001D9E01u) xdk_xapi_get_devices(sub_002B409D_gen);
    else sub_002B409D_gen();
}

/* XInputGetState (stdcall: handle, XINPUT_STATE*): called only from the pad update 0x1DA324 (return 0x1DA416), once per
 * pad object, its port at [esi+0x10] (esi is the object there and kept across the call). Every port goes to the
 * settings menu's pause (it presses only on pad 1's); pad 1's port then feeds the step lock's pad tools, so record and
 * replay see the pause press. Each port is logged once. */
extern void sub_002BACA9_gen(void);
void sub_002BACA9(void)
{
    static uint32_t logged;
    uint32_t ret = MEM32(esp), state = MEM32(esp + 8), obj = esi;
    sub_002BACA9_gen();
    if (ret != 0x001DA416u || eax != 0)
        return;
    uint32_t port = MEM32(obj + 0x10);
    if (port < 4 && !(logged & (1u << port))) {
        logged |= 1u << port;
        fprintf(stderr, "[pad] XInputGetState: port %u, state buffer %08X\n", port, state);
    }
    if (hpgof_pause_pad(port, state)) {   /* pad 1's port */
        sl_pad_state(state);            /* a replay puts the recorded pad here */
        hpgof_tweaks_pad(state);        /* the movie skip sees the pad the game sees */
    } else
        hpgof_pad2(state);              /* nothing unless HPGOF_PAD2_STEPS is set (proof runs) */
}

/* ---- movies (tweaks.c) ---------------------------------------------------------------------------------------------
 * The opener 0x68080 (ecx = manager, name at [esp+4], ret 0xC): left out, it returns with no player, the game's "no
 * movie". The update 0x6BEF0 (player in ecx, plain ret): a skip ends it as the game's own no-frame branch does. */
extern void sub_00068080_gen(void);
void sub_00068080(void)
{
    if (hpgof_movie_omit(ecx, MEM32(esp + 4))) {
        eax = 0;
        esp += 16;   /* the return address and 12 bytes of arguments */
        return;
    }
    sub_00068080_gen();
}

extern void sub_0006BEF0_gen(void);
void sub_0006BEF0(void)
{
    uint32_t player = ecx;
    if (hpgof_movie_skip_now(player)) {
        SET_LO8(eax, 1);
        esp += 4;
        return;
    }
    sub_0006BEF0_gen();
    hpgof_movie_updated(player);
}

/* The Havok world step (only from the physics manager 0x31F80 on its pre-tick message, dt 0.05 s): one per gameplay
 * tick in play, so the step lock's race batch (step log line, stall, shots) comes after it. */
extern void sub_00217D90_gen(void);
void sub_00217D90(void)
{
    sub_00217D90_gen();
    sl_race_batch(0);
}

/* ---- the picture (view.c) ---------------------------------------------------------------------------------------- */
extern void sub_000AF460_gen(void);   /* the projection builder */
void sub_000AF460(void)
{
    hpgof_view_projection(MEM32(esp));
    sub_000AF460_gen();
}

extern void sub_000B7B80_gen(void);   /* the render camera's per-frame update */
void sub_000B7B80(void)
{
    hpgof_view_cull();
    sub_000B7B80_gen();
}

extern void sub_000A8D30_gen(void);   /* 2D mesh begin */
void sub_000A8D30(void)
{
    uint32_t ctx = ecx;
    sub_000A8D30_gen();
    hpgof_view_mesh_begun(ctx);
}

extern void sub_000C7C50_gen(void);   /* text print */
void sub_000C7C50(void)
{
    hpgof_view_text(MEM32(esp));
    sub_000C7C50_gen();
    hpgof_view_text(0);
}

extern void sub_000A9820_gen(void);   /* screen-space submits */
extern void sub_000A9950_gen(void);
extern void sub_000A9A90_gen(void);
void sub_000A9820(void) { hpgof_view_submit(MEM32(esp), MEM32(esp + 8)); sub_000A9820_gen(); }
void sub_000A9950(void) { hpgof_view_submit(MEM32(esp), MEM32(esp + 8)); sub_000A9950_gen(); }
void sub_000A9A90(void) { hpgof_view_submit(MEM32(esp), MEM32(esp + 8)); sub_000A9A90_gen(); }
