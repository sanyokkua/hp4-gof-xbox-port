/**
 * Manual function overrides and ICALL diagnostics -- Harry Potter and the
 * Goblet of Fire (Xbox, NTSC-US).
 *
 * Started from the Chamber of Secrets port's file with every hook that belongs to
 * that executable removed (their addresses mean nothing in this one). The list of
 * what they did is docs/PORTING.md, "CoS hooks to re-find for HP3": each is re-found
 * by signature and added here in phase 2.
 *
 * A hook is a strong definition of a lifted function's name (void sub_XXXXXXXX(void))
 * in this file: tools.recomp --exclude-manual reads it and skips the generated body,
 * and the hook calls the original through `extern void sub_XXXXXXXX_gen(void)`.
 * Optional hooks the runtime calls have weak no-op defaults in the runtime itself
 * (Mach-O cannot link an undefined weak reference): xbox_after_vblank_dpc in
 * engine/xboxrecomp/src/kernel/kernel_bridge.c, nv2a_mtl_movie_tick in
 * xbox_memory_layout.c. Define the name here to use one.
 *
 * This file provides:
 *   - recomp_lookup_manual()  : intercept specific Xbox VAs with hand-written code
 *   - recomp_icall_fail_log() : log when an indirect call target can't be resolved
 *   - ICALL trace ring buffer  : globals used by the RECOMP_ICALL macro
 *
 * The recomp pipeline generates an auto-dispatch table (recomp_lookup) that
 * resolves most function addresses. recomp_lookup_manual() is called FIRST,
 * giving you a chance to override any function with a custom implementation.
 */

#include <stdio.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <strings.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>
#include <math.h>

/* The generated register model (g_eax/g_esp are thread-local there) and the
 * XBOX_PTR/MEM32 accessors; the register names below are its macros. */
#define RECOMP_GENERATED_CODE
#include "recomp_funcs.h"

/* ── ICALL trace ring buffer ───────────────────────────────── */

/*
 * These globals are written by the RECOMP_ICALL macro (defined in
 * recomp_types.h) every time an indirect call is dispatched. When a
 * crash occurs, the VEH handler or recomp_icall_fail_log() can dump
 * the last 16 call targets to help you trace what happened.
 *
 * The runtime owns them: xbox_kernel defines all three in
 * src/kernel/xbox_memory_layout.c, and recomp_types.h declares them extern.
 * Declare, do not define -- a definition here as well is a duplicate symbol,
 * and a project copied from this template failed to link on all three:
 *
 *   xbox_memory_layout.obj : error LNK2005: g_icall_count already defined
 *                            in recomp_manual.obj
 */
extern volatile uint32_t g_icall_trace[16];
extern volatile uint32_t g_icall_trace_idx;
extern volatile uint64_t g_icall_count;

typedef void (*recomp_func_t)(void);

/* ── Register state (defined in xbox_memory_layout.c) ──────── */

extern ptrdiff_t g_xbox_mem_offset;

/* ── XDK 5849 glue ────────────────────────────────────────────
 *
 * The same XDK as NFS Underground 2: every address below was found with
 * tools/sigmatch.py from PoA's hook (itself from NFSU2's) and checked instruction by instruction
 * (tools/xdis.py, branch targets aside, identical): docs/PORTING.md, step 2. */

/* ── CRT memmove/memcpy (0x00276A70, 0x00279710) ──────────────
 *
 * Two copies of the MSVC CRT memmove (memcpy is the same body). Their tail and
 * backward-copy paths dispatch through vectors indexed with a negative
 * register, which the lifter cannot follow: copies lost their tail. Replaced by
 * the host memmove. cdecl (dst, src, count), returns dst. */
static void crt_memmove(void)
{
    uint32_t dst = MEM32(esp + 4);
    uint32_t src = MEM32(esp + 8);
    uint32_t n   = MEM32(esp + 12);

    if (n)
        memmove((void *)XBOX_PTR(dst), (const void *)XBOX_PTR(src), n);
    eax = dst;
    esp += 4;   /* return address; cdecl, the caller pops the arguments */
}

void sub_00276A70(void) { crt_memmove(); }
void sub_00279710(void) { crt_memmove(); }

/* ── D3D fence wait, D3D_BlockOnTime (0x0029A840) ────────────
 *
 * stdcall (fence, flags), ret 8. Device through the global at 0x002A6CC8:
 *   +0x2C  write sequence, +0x30  pointer to the GPU's semaphore.
 * With the pushbuffer executor (RECOMP_PB_EXEC) the real semaphore is handed to
 * it once and the original wait runs; without it the GPU is reported caught up. */
#define HPGOF_D3D_DEVICE_PTR 0x002A6CC8u
extern void nv2a_pb_set_semaphore_target(uint32_t guest_va);
extern void sub_0029A840_gen(void);

void sub_0029A840(void)
{
    static int exec = -1;
    uint32_t dev = MEM32(HPGOF_D3D_DEVICE_PTR);
    uint32_t sem = dev ? MEM32(dev + 0x30) : 0;

    if (exec < 0)
        exec = getenv("RECOMP_PB_EXEC") != NULL;
    if (exec) {
        static uint32_t registered;
        if (sem && sem != registered) {
            nv2a_pb_set_semaphore_target(sem);
            fprintf(stderr, "[D3D] GPU semaphore at 0x%08X\n", sem);
            registered = sem;
        }
        sub_0029A840_gen();
        return;
    }
    if (sem)
        MEM32(sem) = MEM32(dev + 0x2C);     /* "GPU" is always caught up */
    eax = 0;
    esp += 4 + 8;                           /* return address, 2 stdcall args */
}

/* ── D3D interrupt handlers at DISPATCH_LEVEL ────────────────
 *
 * D3D services the GPU from its DPC ((D3D DPC)) and, with the interrupt
 * masked, from its own busy-waits on the game thread: both call the vblank
 * handler (0x002A2190) and the PGRAPH handler (0x002A2700). On the Xbox the two
 * never interleave; here the DPC runs on the kernel timer thread, and a flip
 * whose target vblank moved past while it was computed stayed pending forever
 * (NFSU2's hang). Run both at DISPATCH_LEVEL, letting the guest lock go for the
 * raise as a kernel call would. */
extern uint8_t xbox_KfRaiseIrql(uint8_t irql);
extern void xbox_KfLowerIrql(uint8_t irql);
extern uint8_t xbox_CurrentIrql(void);
extern int xbox_gil_suspend(void);
extern void xbox_gil_resume(int depth);
extern void xbox_Nv2aVblankTaken(void);
extern void nv2a_pb_flip_retired(unsigned n);

static uint8_t d3d_isr_enter(void)
{
    uint8_t old = xbox_CurrentIrql();

    if (old < 2) {
        int d = xbox_gil_suspend();
        old = xbox_KfRaiseIrql(2);
        xbox_gil_resume(d);
    }
    return old;
}

static void d3d_isr_leave(uint8_t old)
{
    if (old < 2)
        xbox_KfLowerIrql(old);
}

/* Vblank handler, thiscall; flips retired = D3D's retire index at +0x1BC of the
 * block in ecx (read at DISPATCH only, so a retire is never counted twice). */
extern void sub_002A2190_gen(void);

void sub_002A2190(void)
{
    uint32_t blk = ecx;
    uint8_t old = d3d_isr_enter();
    uint32_t head = MEM32(blk + 0x1BC);

    xbox_Nv2aVblankTaken();
    sub_002A2190_gen();
    nv2a_pb_flip_retired(MEM32(blk + 0x1BC) - head);
    d3d_isr_leave(old);
}

/* PGRAPH handler, thiscall, ecx = the device's hardware block. Takes a
 * software-method trap (NOP(5) sets BlockOnTime's event, a flip trap queues the
 * flip); the executor posts traps under a lock held here, and a call that found
 * one reports it taken (nv2a_pb_exec.c). The title's flip interval is kept. */
extern void sub_002A2700_gen(void);
extern void nv2a_pb_trap_lock(void);
extern void nv2a_pb_trap_unlock(void);
extern void nv2a_pb_trap_taken(void);

static int fps_cap(void);

void sub_002A2700(void)
{
    volatile uint32_t *nv = (volatile uint32_t *)XBOX_PTR(0xFD000000u);
    uint32_t blk = ecx;
    uint8_t old = d3d_isr_enter();
    uint32_t nsource, head;

    nv2a_pb_trap_lock();
    head = MEM32(blk + 0x1BC);
    nsource = nv[0x400108 / 4];
    /* Present's NOP trap word is (interval bits << 5) | 1, bits 0..2 = 1/2/3 for 1/2/4 vblanks (same D3D
     * code and format as CoS, NFSU1, NFSU2). GoF asks for 1 vblank (6B000121 in menus and levels);
     * HPGOF_FPS=30 rewrites it to 2 as the trap is taken. */
    if (nsource && (nv[0x400704 / 4] & 0xFFFFu) == 0x0100u && fps_cap() == 30) {
        uint32_t data = nv[0x400708 / 4];
        if ((data & 0x1Fu) == 1u && ((data >> 5) & 7u) == 1u) {
            static int told;
            nv[0x400708 / 4] = (data & ~(7u << 5)) | (2u << 5);
            if (!told++)
                fprintf(stderr, "[fps] flip interval 1 -> 2 vblanks (trap word %08X)\n", data);
        }
    }
    {   /* HPGOF_FLIP_LOG=1: flip traps a second, every 2 s */
        static int fl = -1; static unsigned nflip; static struct timespec t0;
        if (fl < 0) { const char *e = getenv("HPGOF_FLIP_LOG"); fl = e && *e == '1'; clock_gettime(CLOCK_MONOTONIC, &t0); }
        if (fl && nsource && (nv[0x400704 / 4] & 0xFFFFu) == 0x0100u && (nv[0x400708 / 4] & 0x1Fu) == 1u) {
            struct timespec t; double dt;
            nflip++;
            clock_gettime(CLOCK_MONOTONIC, &t);
            dt = (t.tv_sec - t0.tv_sec) + (t.tv_nsec - t0.tv_nsec) / 1e9;
            if (dt >= 2.0) {
                fprintf(stderr, "[flip] %.1f/s (word %08X)\n", nflip / dt, nv[0x400708 / 4]);
                nflip = 0; t0 = t;
            }
        }
    }
    {   /* HPGOF_TRAP_LOG=1: each PGRAPH handler call */
        static int lg = -1;
        if (lg < 0) { const char *e = getenv("HPGOF_TRAP_LOG"); lg = e && *e == '1'; }
        if (lg) fprintf(stderr, "[trap] PGRAPH handler: NSOURCE %08X INTR %08X ADDR %08X DATA %08X\n",
                        nsource, nv[0x400100 / 4], nv[0x400704 / 4], nv[0x400708 / 4]);
    }
    sub_002A2700_gen();
    nv2a_pb_flip_retired(MEM32(blk + 0x1BC) - head);
    if (nsource)
        nv2a_pb_trap_taken();
    nv2a_pb_trap_unlock();
    d3d_isr_leave(old);
}

/* ── DirectSound DSP command post (0x002AC1C2) ───────────────
 *
 * thiscall. Stores a command code at scratch + 0x810 (scratch = ***(this+8+0x10))
 * and spins until the DSP zeroes it. There is no DSP: register the word with
 * the runtime's completion list, then run the original. */
extern int xbox_ApuDspAckWord(uint32_t va);
extern void sub_002AC1C2_gen(void);

void sub_002AC1C2(void)
{
    uint32_t obj = MEM32(ecx + 8);
    uint32_t blk = obj ? MEM32(obj + 0x10) : 0;
    uint32_t scratch = blk ? MEM32(blk) : 0;

    if (scratch)
        xbox_ApuDspAckWord(scratch + 0x810);
    sub_002AC1C2_gen();
}

/* ── DirectSound AC'97 channel reset (0x002B1BBB) ────────────
 *
 * thiscall, ecx = channel object. Sets RR (bit 1) in the channel's NABM control
 * byte (NABM base table 0x002B2808, byte at base + 0xFEC0010B), then waits for it
 * to clear -- but the load is hoisted out of the loop (0x2B1BE8, loop 0x2B1BF1),
 * so it spins on a register copy forever. Same function with the reset done at
 * once; the lock (0x2A9D30/0x2A9D52), the descriptor base store, the 0xFEC0017C
 * write for channel 1 and the re-arm (0x2B19C5) are as the original. */
void sub_002B1BBB(void)
{
    uint32_t ebp_saved = g_ebp, frame, chan, nabm;

    PUSH32(esp, ebp_saved);
    frame = esp;
    g_ebp = frame;
    g_seh_ebp = frame;
    esp -= 8;
    MEM32(frame - 4) = 0;
    PUSH32(esp, esi);
    esi = ecx;
    chan = esi;

    ecx = frame - 8;
    PUSH32(esp, 0x002B1BCFu); RECOMP_ABI_CALL(0x002A9D30u, sub_002A9D30);

    nabm = MEM32(MEM32(chan) * 4 + 0x002B2808u);
    MEM8(nabm + 0xFEC0010Bu) = 2;
    MEM8(nabm + 0xFEC0010Bu) &= (uint8_t)~2u;   /* reset complete */
    eax = nabm;
    SET_LO8(ecx, 0);

    MEM32(nabm + 0xFEC00100u) = MEM32(chan + 0x1C);
    if (MEM32(chan) == 1)
        MEM32(0xFEC0017Cu) = MEM32(chan + 0x28);

    PUSH32(esp, 1);
    PUSH32(esp, 1);
    ecx = chan;
    PUSH32(esp, MEM8(chan + 0x24));
    PUSH32(esp, MEM8(chan + 0x25));
    eax = MEM8(chan + 0x25);
    g_ebp = frame;
    g_seh_ebp = frame;
    PUSH32(esp, 0x002B1C22u); RECOMP_ABI_CALL(0x002B19C5u, sub_002B19C5);

    ecx = frame - 8;
    g_ebp = frame;
    g_seh_ebp = frame;
    PUSH32(esp, 0x002B1C2Au); RECOMP_ABI_CALL(0x002A9D52u, sub_002A9D52);

    POP32(esp, esi);
    esp = frame;
    POP32(esp, ebp_saved);
    g_ebp = ebp_saved;
    esp += 4;
}

/* ── Frame rate (HPGOF_FPS) ──
 * GoF asks for a flip every vblank (trap word 0x...21: 1 vblank) and moves by the real time: the Great
 * Hall's camera is at the same place at the same moment at 30 and 60 fps. So 60 is the title's own rate and
 * HPGOF_FPS=30 only makes every flip wait 2 vblanks (the trap rewrite above). */
static int fps_cap(void)
{
    static int v = -1;
    if (v < 0) {
        const char *e = getenv("HPGOF_FPS");
        v = e && atoi(e) == 30 ? 30 : 60;
        fprintf(stderr, "[fps] frame rate: %d\n", v);
    }
    return v;
}

/* ── Movies: Skip Logo Movies (HPGOF_SKIP_LOGOS=1), Skip Cutscenes = 2: no level movies (HPGOF_SKIP_MOVIES=1) ──
 * sub_00068080 (thiscall, ret 0xC: video, subtitle and audio names, plain char *) builds
 * "Movies/<language>/<name>" and starts EAUK's VP6 player (RCMP::Dynamic::SMPlayer, sub_0006BB60) when the
 * video exists (the video name with its extension, "AVea.VP6"). Names on the disc: logos AVea, AVwbie, AVGofLogo; the level movies AV<level>Intro/Outro;
 * AVAttract, AVHarry/AVHermione/AVRon (character select), AVReward. Returning before the player starts is
 * what a missing movie does: the caller goes on (checked for each kind in scripted runs). */
extern void sub_00068080_gen(void);
static int movie_skip(const char *n)
{
    static int logos = -1, movies;
    if (logos < 0) {
        const char *e = getenv("HPGOF_SKIP_LOGOS");
        logos = e && *e == '1';
        e = getenv("HPGOF_SKIP_MOVIES");
        movies = e && *e == '1';
    }
    if (logos && (!strcasecmp(n, "AVea") || !strcasecmp(n, "AVwbie") || !strcasecmp(n, "AVGofLogo")))
        return 1;
    if (movies) {
        size_t l = strlen(n);
        if ((l > 5 && !strcasecmp(n + l - 5, "Intro")) || (l > 5 && !strcasecmp(n + l - 5, "Outro")))
            return 1;
    }
    return 0;
}

/* The player's update (sub_0006BEF0, thiscall; [this+0x49] = playing): counts the frames a movie is on, so the
 * presenter shows them 4:3 with bars at the sides in 16:9 (the movies are 4:3 pictures the game draws over the
 * whole anamorphic frame; on a 16:9 TV they were stretched). */
volatile uint32_t recomp_movie43_draws;
extern void sub_0006BEF0_gen(void);
extern int usb_gamepad_report(int dev, uint8_t *out, int max);
/* Skip Cutscenes (HPGOF_SKIP_CUTSCENES=1, the default): Start or Back pressed while a movie plays ends it
 * (GoF's own movies can't be skipped: A and Start do nothing in the 40 s campsite intro). The skip is the
 * player's own last frame: the decoder out of frames sets [this+0x48] = 1 (ended), [this+0x49] = 0 (playing)
 * and returns 1 (0x0006BF57..0x0006BF63); the caller (sub_00067FB0) only updates a player whose 0x49 is 1, and
 * the movie's owner sees the end and tears the player down itself. The first version cleared 0x49 and then ran
 * the update, whose 0x49 == 0 branch is the teardown (sub_0006BE60): the player was released twice, and the
 * owner's DADA Lesson One sat on the loading screen (play test 2; timing-dependent, not hit in 8 scripted
 * skips). A press counts only after the buttons were up once in this movie (the A or Start that started it). */
void sub_0006BEF0(void)
{
    static int on = -1;
    static uint32_t cur;        /* the player whose movie is on */
    static int armed;
    if (on < 0) { const char *e = getenv("HPGOF_SKIP_CUTSCENES"); on = !e || *e != '0'; }
    {   /* HPGOF_MOVIE_LOG=1: player updates a second while a movie is on */
        static int lg = -1; static unsigned n; static time_t t0;
        if (lg < 0) { const char *e = getenv("HPGOF_MOVIE_LOG"); lg = e && *e == '1'; t0 = time(NULL); }
        if (lg && MEM8(ecx + 0x49)) {
            static struct timespec ts0; static uint32_t lastf; static double lastt;
            struct timespec ts; double t;
            clock_gettime(CLOCK_MONOTONIC, &ts);
            if (!ts0.tv_sec) ts0 = ts;
            t = (ts.tv_sec - ts0.tv_sec) + (ts.tv_nsec - ts0.tv_nsec) / 1e9;
            if (lg == 1 && t - lastt > 0.1)
                fprintf(stderr, "[movie] %.3f s: no update for %.0f ms (frame %08X)\n", t, (t - lastt) * 1000, MEM32(ecx + 8));
            static unsigned nf; static double lastchg;
            if (MEM32(ecx + 8) != lastf) {
                if (t - lastchg > 0.2)
                    fprintf(stderr, "[movie] %.3f s: same frame for %.0f ms\n", t, (t - lastchg) * 1000);
                nf++; lastchg = t;
            }
            lastt = t; lastf = MEM32(ecx + 8);
            n++;
            if (time(NULL) != t0) { fprintf(stderr, "[movie] %u updates/s, %u frame changes, this %08X\n", n, nf, ecx); n = 0; nf = 0; t0 = time(NULL); }
        }
    }
    if (MEM8(ecx + 0x49)) {
        uint8_t rep[20];
        int btn = usb_gamepad_report(0, rep, (int)sizeof rep) >= 20 ? rep[2] & 0x30 : 0;   /* Start 0x10, Back 0x20 */
        recomp_movie43_draws++;
        if (cur != ecx) { cur = ecx; armed = 0; }
        if (!btn) armed = 1;
        else if (on && armed) {
            fprintf(stderr, "[movie] skipped by the player\n");
            MEM8(ecx + 0x48) = 1;
            MEM8(ecx + 0x49) = 0;
            cur = 0;
            eax = (eax & ~0xFFu) | 1u;      /* mov al, 1 */
            esp += 4;                       /* ret */
            return;
        }
    } else if (cur == ecx) {
        cur = 0;
    }
    sub_0006BEF0_gen();
}

void sub_00068080(void)
{
    char name[64] = "";
    uint32_t p = MEM32(esp + 4);
    for (int i = 0; p && i < 63; i++) {
        name[i] = (char)MEM8(p + i);
        if (!name[i]) break;
    }
    {   /* the base name: "AVea.VP6" -> "AVea" */
        char base[64]; char *dot;
        strcpy(base, name);
        if ((dot = strrchr(base, '.'))) *dot = 0;
        if (movie_skip(base)) {
            fprintf(stderr, "[movie] %s skipped\n", name);
            esp += 4 + 12;      /* ret 0xC */
            return;
        }
    }
    if (0) {
        fprintf(stderr, "[movie] %s skipped\n", name);
        esp += 4 + 12;      /* ret 0xC */
        return;
    }
    fprintf(stderr, "[movie] %s\n", name);
    sub_00068080_gen();
}

/* ── Controllers: XAPI's XInput answered from the host pad ─────────────
 *
 * CoS's hook (from MiddleDucky/HP-PS-Xbox-Recomp's hle_input.c, MIT), addresses
 * from HP-POA's hle_input.c re-found for GoF by sigmatch against PoA: XInputOpen/Close/
 * GetState match by signature (GoF does not link XInputGetCapabilities), SetState is the same code, and
 * XInitDevices walks the driver table 0x2B30F4..0x2B3104 as CoS's walks its own.
 * The emulated OHCI pad does work for PoA's menus (HPGOF_XINPUT_USB=1 reaches the
 * main menu as well); the direct path is kept as in CoS because XInputSetState
 * there waits on the pad's interrupt OUT pipe, which never answers (CoS hung the
 * first time Harry was hit), and HP-PS saw sticks arrive late. XGetDevices and
 * XGetDeviceChanges stay XAPI's and read the device-type record kept below.
 * HPGOF_XINPUT_USB=1 keeps XAPI's own bodies on the emulated USB. */
#include <pthread.h>
#define XPP_GAMEPAD_TYPE 0x002B3194u  /* g_DeviceType_Gamepad (class 0x401 record 0x2B31E0): Current, Change, Previous */
#define XPP_TYPES_BEGIN  0x002B30E4u  /* the linked device type records, begin .. end */
#define XPP_TYPES_END    0x002B30ECu
#define XI_HANDLE_BASE   0x5ADE0010u  /* opaque handles, never dereferenced by the title */
#define XI_MAX_HANDLES   32
#define XI_PORTS         2
#define ARG(i)           MEM32(esp + 4u + 4u * (i))

extern int usb_gamepad_connected(int dev);
extern int usb_gamepad_report(int dev, uint8_t *out, int max);
extern void usb_gamepad_output(int dev, const uint8_t *data, int len);
extern void xbox_GuestSetEvent(uint32_t token);

static pthread_mutex_t s_xi_lock = PTHREAD_MUTEX_INITIALIZER;
static struct { int used; uint32_t port, packet; uint8_t last[16]; } s_xi[XI_MAX_HANDLES];

static int xi_hle(void)
{
    static int on = -1;
    if (on < 0) {
        const char *e = getenv("HPGOF_XINPUT_USB");
        on = !(e && *e == '1');
        fprintf(stderr, "[input] XInput %s\n", on ? "from the host pad (direct)" : "through the emulated USB");
    }
    return on;
}

static void xi_update_ports(void)
{
    uint32_t cur = 0, old;
    int p;
    for (p = 0; p < XI_PORTS; p++)
        if (usb_gamepad_connected(p))
            cur |= 1u << p;
    pthread_mutex_lock(&s_xi_lock);
    old = MEM32(XPP_GAMEPAD_TYPE);
    if (cur != old) {
        __atomic_fetch_or((uint32_t *)XBOX_PTR(XPP_GAMEPAD_TYPE + 4), cur ^ old, __ATOMIC_SEQ_CST);
        MEM32(XPP_GAMEPAD_TYPE) = cur;
        fprintf(stderr, "[input] controller ports now %X (was %X)\n", cur, old);
    }
    pthread_mutex_unlock(&s_xi_lock);
}

static void *xi_poller(void *unused)
{
    (void)unused;
    for (;;) {
        usleep(250000);
        xi_update_ports();
    }
    return NULL;
}

static int xi_index(uint32_t h)
{
    uint32_t i = (h - XI_HANDLE_BASE) / 16u;
    if (h < XI_HANDLE_BASE || (h - XI_HANDLE_BASE) % 16u || i >= XI_MAX_HANDLES || !s_xi[i].used)
        return -1;
    return (int)i;
}

/* XInitDevices(dwPreallocTypeCount, PreallocTypes), ret 8. The pads arrive from
 * the poller 250 ms in, as insertions, as on the console. */
extern void sub_002B33CC_gen(void);
void sub_002B33CC(void)
{
    static int poller;
    uint32_t t;
    int i;
    if (!xi_hle()) { sub_002B33CC_gen(); return; }
    for (t = XPP_TYPES_BEGIN; t < XPP_TYPES_END; t += 4) {
        uint32_t info = MEM32(t), type = info ? MEM32(info + 4) : 0;
        if (type)
            for (i = 0; i < 3; i++) MEM32(type + 4u * i) = 0;
    }
    for (i = 0; i < 3; i++) MEM32(XPP_GAMEPAD_TYPE + 4u * i) = 0;
    if (!poller) {
        pthread_t th;
        poller = 1;
        pthread_create(&th, NULL, xi_poller, NULL);
        pthread_detach(th);
    }
    esp += 4 + 8;
}

/* XInputOpen(DeviceType, dwPort, dwSlot, pPollingParameters) -> HANDLE */
extern void sub_002BAC47_gen(void);
void sub_002BAC47(void)
{
    uint32_t type = ARG(0), port = ARG(1);
    int i;
    if (!xi_hle()) { sub_002BAC47_gen(); return; }
    eax = 0;
    if (type == XPP_GAMEPAD_TYPE && port < XI_PORTS)
        for (i = 0; i < XI_MAX_HANDLES; i++)
            if (!s_xi[i].used) {
                memset(&s_xi[i], 0, sizeof s_xi[i]);
                s_xi[i].used = 1;
                s_xi[i].port = port;
                eax = XI_HANDLE_BASE + 16u * (uint32_t)i;
                break;
            }
    fprintf(stderr, "[input] XInputOpen(port %u) = %08X\n", port, eax);
    esp += 4 + 16;
}

/* XInputClose(hDevice) */
extern void sub_002BAC9D_gen(void);
void sub_002BAC9D(void)
{
    int i;
    if (!xi_hle()) { sub_002BAC9D_gen(); return; }
    i = xi_index(ARG(0));
    if (i >= 0) s_xi[i].used = 0;
    esp += 4 + 4;
}

/* XInputGetState(hDevice, pState): packet number bumped when the report changes.
 * HPGOF_PAD_LOG=1 logs every change. */
extern void sub_002BACA9_gen(void);
void sub_002BACA9(void)
{
    uint32_t st = ARG(1);
    uint8_t rep[20];
    int i = xi_hle() ? xi_index(ARG(0)) : -2, k;
    if (i == -2) { sub_002BACA9_gen(); return; }
    int have = i >= 0 && usb_gamepad_connected((int)s_xi[i].port)
            && usb_gamepad_report((int)s_xi[i].port, rep, (int)sizeof rep) >= 20;
    if (i < 0) {
        eax = 6;
    } else if (!have) {
        eax = 1167;
    } else {
        if (memcmp(rep + 2, s_xi[i].last, 16)) {
            static int log = -1;
            s_xi[i].packet++;
            if (log < 0) { const char *e = getenv("HPGOF_PAD_LOG"); log = e && *e == '1'; }
            if (log)
                fprintf(stderr, "[pad] port %u buttons %02X analog %02X %02X %02X %02X %02X %02X %02X %02X"
                        " LX %d LY %d RX %d RY %d\n", s_xi[i].port, rep[2], rep[4], rep[5], rep[6], rep[7],
                        rep[8], rep[9], rep[10], rep[11], (int16_t)(rep[12] | rep[13] << 8),
                        (int16_t)(rep[14] | rep[15] << 8), (int16_t)(rep[16] | rep[17] << 8),
                        (int16_t)(rep[18] | rep[19] << 8));
            memcpy(s_xi[i].last, rep + 2, 16);
        }
        MEM32(st) = s_xi[i].packet;
        MEM16(st + 4) = rep[2];
        if (s_xi[i].port == 0) {
            static uint8_t was;
            uint8_t now = rep[2] & 0x30u;       /* Start, Back */
            was = now;
        }
        for (k = 0; k < 8; k++) MEM8(st + 6 + k) = rep[4 + k];
        for (k = 0; k < 8; k++) MEM8(st + 14 + k) = rep[12 + k];
        eax = 0;
    }
    esp += 4 + 8;
}

/* XInputSetState(hDevice, pFeedback): rumble to the host pad, completes at once
 * (XAPI would complete it from the pad's interrupt OUT pipe, which never answers
 * here). XINPUT_FEEDBACK: { dwStatus, hEvent, ... }, XINPUT_RUMBLE at 0x42. */
void sub_002BAD1C(void)
{
    uint32_t fb = ARG(1);
    int i = xi_index(ARG(0));
    if (fb) {
        uint8_t out[6] = { 0x00, 0x06, MEM8(fb + 0x42), MEM8(fb + 0x43), MEM8(fb + 0x44), MEM8(fb + 0x45) };
        uint32_t event = MEM32(fb + 4);
        usb_gamepad_output(i >= 0 ? (int)s_xi[i].port : 0, out, 6);
        MEM32(fb) = 0;                              /* ERROR_SUCCESS */
        if (event)
            xbox_GuestSetEvent(event);
    }
    eax = 997;                                      /* ERROR_IO_PENDING, as XAPI returns */
    esp += 4 + 8;
}
#undef ARG

/*
 * Return a function pointer to override the given Xbox VA, or NULL
 * to fall through to the auto-generated dispatch table.
 *
 * This is called on every indirect call (RECOMP_ICALL) and every
 * direct call through the dispatch table, so keep it fast. A chain
 * of if-statements on uint32_t compiles to a simple comparison
 * sequence; for large override tables, consider a sorted array
 * with binary search.
 *
 * Examples of common override patterns:
 *
 *   // Trace wrapper: log entry/exit around the generated function
 *   extern void sub_00012345(void);
 *   static void traced_sub_00012345(void) {
 *       fprintf(stderr, "[TRACE] sub_00012345 entered, eax=0x%08X\n", g_eax);
 *       sub_00012345();
 *       fprintf(stderr, "[TRACE] sub_00012345 returned, eax=0x%08X\n", g_eax);
 *   }
 *
 *   // Stub: skip a function entirely (return 0 in eax)
 *   static void stub_00067890(void) {
 *       g_eax = 0;
 *   }
 *
 *   // Fix: replace a broken lifted function with correct C
 *   static void fixed_sub_000ABCDE(void) {
 *       // Read arguments from stack/registers per calling convention
 *       uint32_t arg1 = g_ecx;
 *       uint32_t arg2 = MEM32(g_esp + 4);
 *       // ... correct implementation ...
 *       g_eax = result;
 *   }
 */
recomp_func_t recomp_lookup_manual(uint32_t xbox_va)
{
    /*
     * TODO: Add your overrides here. Examples:
     *
     * if (xbox_va == 0x00012345) return traced_sub_00012345;
     * if (xbox_va == 0x00067890) return stub_00067890;
     * if (xbox_va == 0x000ABCDE) return fixed_sub_000ABCDE;
     */

    return (recomp_func_t)0;
}

/* ── ICALL failure logging ─────────────────────────────────── */

#include <execinfo.h>

/* The first wild calls name their caller. A burst of them means a list or object
 * holds garbage; the lifted functions on the host stack say which one walked it (the
 * ring of targets alone does not). Title-specific context (an entity pool, say) goes
 * here when a hook knows one. */
static void icall_wild_context(uint32_t va)
{
    static int printed;
    (void)va;
    if (printed >= 4) return;
    printed++;
    fprintf(stderr, "  guest call site: return to %08X; eax %08X ecx %08X edx %08X ebx %08X esi %08X edi %08X\n",
            MEM32(g_esp), g_eax, g_ecx, g_edx, g_ebx, g_esi, g_edi);
    fprintf(stderr, "  last indirect targets (oldest first):");
    for (int i = 0; i < 16; i++) {
        uint32_t t = g_icall_trace[(g_icall_trace_idx - 16 + i) & (ICALL_TRACE_SIZE - 1)];
        fprintf(stderr, " %08X", t);
    }
    fprintf(stderr, "\n");
}

static void icall_fail_backtrace(void)
{
    static int printed;
    void *frames[10];
    int n;
    if (printed >= 6)
        return;
    printed++;
    n = backtrace(frames, 10);
    fprintf(stderr, "  called from:\n");
    backtrace_symbols_fd(frames + 2, n > 2 ? n - 2 : 0, 2);
}

/*
 * Called when RECOMP_ICALL cannot resolve a target address.
 * This usually means one of:
 *   - A vtable dispatch to an address not in the dispatch table
 *   - A function pointer loaded from uninitialized or corrupt memory
 *   - A kernel thunk address that the bridge doesn't handle
 *
 * During early bring-up you will see many of these. Most are harmless
 * (the ICALL macro pops the dummy return address and continues).
 * Focus on the ones that cause crashes or incorrect behavior.
 */
void recomp_icall_fail_log(uint32_t va)
{
    fprintf(stderr, "[ICALL] Failed to resolve VA 0x%08X (total calls: %llu)\n",
            va, (unsigned long long)g_icall_count);

    /* Dump last 16 call targets from the ring buffer */
    fprintf(stderr, "  Recent ICALL targets:\n");
    for (int i = 0; i < 16; i++) {
        int idx = (g_icall_trace_idx - 16 + i) & 15;
        if (g_icall_trace[idx])
            fprintf(stderr, "    [%2d] 0x%08X\n", i, g_icall_trace[idx]);
    }
    icall_wild_context(va);
    icall_fail_backtrace();
    fflush(stderr);
}

/* An indirect call whose target is not code: a null or wild function pointer.
 *
 * Skipping these is right -- calling a data address is worse -- but skipping
 * them *silently* is not. They almost always arrive inside a loop, so the
 * symptom is a hang with no output rather than a diagnosable null vtable call.
 *
 * Rate-limited per address: a spin can produce millions of these, and the
 * useful information is which addresses occur, not how often.
 */
void recomp_icall_not_code_log(uint32_t va)
{
    enum { SLOTS = 16 };
    static uint32_t seen[SLOTS];
    static uint64_t hits[SLOTS];
    static int count;
    int i;

    for (i = 0; i < count; i++)
        if (seen[i] == va)
            break;
    if (i == count) {
        if (count == SLOTS)
            return;
        seen[count] = va;
        hits[count] = 0;
        count++;
    }
    hits[i]++;
    /* Report at 1, 10, 100, 1000 ... rather than once. A single line says a
     * wild pointer was skipped; the progression says it is being skipped in a
     * loop, which is the difference between a curiosity and the reason the
     * title is hung. */
    {
        uint64_t n = hits[i];
        while (n >= 10 && n % 10 == 0)
            n /= 10;
        if (n != 1)
            return;
    }
    fprintf(stderr, "[ICALL] target 0x%08X is not code -- skipped %llu time(s) "
                    "(null or wild function pointer, at call #%llu)\n",
            va, (unsigned long long)hits[i],
            (unsigned long long)g_icall_count);
    icall_wild_context(va);
    icall_fail_backtrace();
    fflush(stderr);
}

/* ── Untranslated instructions ───────────────────────────────────────────
 *
 * The lifter emits RECOMP_UNIMPL(text, va) at every instruction it has no
 * translation for, in place of the bare comment it used to leave. The
 * instruction is still a no-op; this only stops the omission being silent.
 * RECOMP_UNIMPL_TRAP=1 aborts at the first hit, at the guest address of the
 * cause rather than wherever the damage surfaces. */
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

void recomp_unimpl(const char *text, uint32_t va)
{
    static int printed;
    const char *trap = getenv("RECOMP_UNIMPL_TRAP");
    int stop = trap && *trap && *trap != '0';

    if (printed < 50 || stop) {
        printed++;
        fprintf(stderr,
                "[UNIMPL] untranslated instruction REACHED: `%s` at 0x%08X"
                " (a no-op; set RECOMP_UNIMPL_TRAP=1 to stop here)\n",
                text, va);
        fflush(stderr);
    }
    if (stop) abort();
}

/* Dev: HPGOF_WATCH_FMT=<hex dword>,<seconds>: at that time, find every dword of that value in main RAM (a texture
 * header's Format, e.g. 06710B29 for a 128x64 P8 text texture), write-protect their pages and log the lifted
 * function (dladdr of the host pc) that writes within 16 bytes of one (Options "(" glyph, PORTING 1d). Pages are
 * protected again at each vblank. */
#include <signal.h>
#include <dlfcn.h>
#include <sys/mman.h>
extern size_t xbox_GetMappedSize(void);
#define WATCH_MAX 64
static uint32_t s_wva[WATCH_MAX]; static int s_nw;
static volatile int s_w_armed;
static struct sigaction s_w_prev[2];
static void w_protect(int prot)
{
    for (int i = 0; i < s_nw; i++)
        mprotect((void *)((uintptr_t)XBOX_PTR(s_wva[i]) & ~(uintptr_t)0x3FFF), 0x4000, prot);
}
static void w_handler(int sig, siginfo_t *si, void *uc)
{
    uintptr_t a = (uintptr_t)si->si_addr;
    int hit = -1, mine = 0;
    for (int i = 0; i < s_nw; i++) {
        uintptr_t h = (uintptr_t)XBOX_PTR(s_wva[i]);
        if ((a & ~(uintptr_t)0x3FFF) == (h & ~(uintptr_t)0x3FFF)) mine = 1;
        if (a + 16 >= h && a <= h + 16) hit = i;
    }
    if (mine) {
        if (hit >= 0) {
            Dl_info di; void *pc = NULL;
#if defined(__aarch64__)
            pc = (void *)((ucontext_t *)uc)->uc_mcontext->__ss.__pc;
#endif
            memset(&di, 0, sizeof di);
            dladdr(pc, &di);
            fprintf(stderr, "[watch] write %08X (header %08X %+d) by %s\n",
                    (unsigned)(a - (uintptr_t)g_xbox_mem_offset), s_wva[hit],
                    (int)(a - (uintptr_t)XBOX_PTR(s_wva[hit])), di.dli_sname ? di.dli_sname : "?");
        }
        w_protect(PROT_READ | PROT_WRITE);
        s_w_armed = 0;
        return;
    }
    {
        struct sigaction *p = &s_w_prev[sig == SIGBUS];
        if (p->sa_flags & SA_SIGINFO) p->sa_sigaction(sig, si, uc);
        else if (p->sa_handler != SIG_DFL && p->sa_handler != SIG_IGN) p->sa_handler(sig);
        else { signal(sig, SIG_DFL); raise(sig); }
    }
}
/* Dev: HPGOF_PEEK=<hex addr>,<hex addr>,...: every 300 vblanks (5 s), each dword as hex and as a float. */
static void peek_log(void)
{
    static int n = -1; static uint32_t a[16]; static unsigned tick;
    if (n < 0) {
        const char *e = getenv("HPGOF_PEEK");
        n = 0;
        while (e && *e && n < 16) {
            a[n++] = (uint32_t)strtoul(e, (char **)&e, 16);
            if (*e == ',') e++; else break;
        }
    }
    if (!n || ++tick % 300) return;
    for (int i = 0; i < n; i++) {
        uint32_t v = MEM32(a[i]); float f; memcpy(&f, &v, 4);
        fprintf(stderr, "[peek] %08X = %08X (%g)\n", a[i], v, f);
    }
}

void xbox_after_vblank_dpc(void)
{
    static int on = -1; static uint32_t fmt; static double at; static struct timespec t0;
    struct timespec now;
    peek_log();
    if (on < 0) {
        const char *e = getenv("HPGOF_WATCH_FMT");
        on = e && strchr(e, ',');
        if (on) { fmt = (uint32_t)strtoul(e, NULL, 16); at = atof(strchr(e, ',') + 1); clock_gettime(CLOCK_MONOTONIC, &t0); }
    }
    if (!on) return;
    clock_gettime(CLOCK_MONOTONIC, &now);
    if (on == 1 && (now.tv_sec - t0.tv_sec) + (now.tv_nsec - t0.tv_nsec) / 1e9 >= at) {
        uint32_t lim = (uint32_t)xbox_GetMappedSize(), a;
        struct sigaction sa;
        if (getenv("HPGOF_WATCH_ADDR")) {   /* a contiguous address is also watched at its RAM alias (a separate host view) */
            uint32_t w = (uint32_t)strtoul(getenv("HPGOF_WATCH_ADDR"), NULL, 16);
            s_wva[s_nw++] = w;
            if (w >= 0x80000000u) s_wva[s_nw++] = w & 0x03FFFFFFu;
            lim = 0;
        }
        for (a = 0x10000; a + 4 <= lim && s_nw < WATCH_MAX; a += 4)
            if (MEM32(a) == fmt) {
                s_wva[s_nw++] = a;
                fprintf(stderr, "[watch] %08X at %08X: %08X %08X %08X %08X [%08X] %08X %08X %08X\n", fmt, a, MEM32(a - 16),
                        MEM32(a - 12), MEM32(a - 8), MEM32(a - 4), MEM32(a), MEM32(a + 4), MEM32(a + 8), MEM32(a + 12));
            }
        memset(&sa, 0, sizeof sa);
        sa.sa_sigaction = w_handler; sa.sa_flags = SA_SIGINFO;
        sigaction(SIGBUS, &sa, &s_w_prev[1]);
        sigaction(SIGSEGV, &sa, &s_w_prev[0]);
        on = 2;
        fprintf(stderr, "[watch] armed on %d address(es)\n", s_nw);
    }
    if (on == 2 && !s_w_armed && s_nw) { s_w_armed = 1; w_protect(PROT_READ); }
}
