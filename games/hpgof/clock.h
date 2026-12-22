/* SPDX-License-Identifier: MIT */
/* Copyright (c) 2026 sanyokkua and contributors. MIT License (see LICENSES/MIT.txt).
 *
 * clock.h -- the step lock's game hooks (clock.c), called from hooks.c. */
#ifndef HPGOF_CLOCK_H
#define HPGOF_CLOCK_H
#include <stdint.h>

uint32_t hpgof_tick_count(uint32_t ret, uint32_t outer, uint32_t host);   /* GetTickCount 0xF43B2 */
void hpgof_pump_enter(void);                    /* the clock pump 0x48870 */
void hpgof_pump_leave(void);
void hpgof_frame_end_enter(uint32_t ret);       /* the frame end 0xA7980 */
void hpgof_frame_end_leave(void);
void hpgof_swap(void);                          /* D3D Swap 0x297DF0 */
void hpgof_sync_100hz(void);                    /* [0x438BA8] / [0x438BAC] from lock time */
int  hpgof_park_timer_thread(uint32_t ret);     /* XAPI WaitForSingleObject 0xF7E66 */
void hpgof_service_pump(uint32_t ret);          /* the service pump 0x1D4D95 */
void hpgof_pad2(uint32_t state);                /* XInputGetState for a port that is not pad 1's: HPGOF_PAD2_STEPS */

#endif
