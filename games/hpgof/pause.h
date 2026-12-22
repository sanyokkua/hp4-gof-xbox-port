/* SPDX-License-Identifier: MIT */
/* Copyright (c) 2026 sanyokkua and contributors. MIT License (see LICENSES/MIT.txt). */
#ifndef HPGOF_PAUSE_H
#define HPGOF_PAUSE_H
#include <stdint.h>
/* After the game's XInputGetState for one pad (port 0..3, its XINPUT_STATE at `state`): while the settings menu has
 * asked for a pause, holds Start on pad 1's port until the game is paused. Returns 1 for pad 1's port: the first port
 * the game polls. */
int hpgof_pause_pad(uint32_t port, uint32_t state);
#endif
