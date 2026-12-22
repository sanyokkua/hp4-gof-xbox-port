/* SPDX-License-Identifier: MIT */
/* Copyright (c) 2026 sanyokkua and contributors. MIT License (see LICENSES/MIT.txt). */
#ifndef HPGOF_VIEW_H
#define HPGOF_VIEW_H
#include <stdint.h>
float hpgof_view_wide(void);                      /* the picture's widening over 4:3 (1 at 4:3) */
void hpgof_view_projection(uint32_t ret);         /* before the projection builder 0xAF460 */
void hpgof_view_cull(void);                       /* before the render camera's per-frame update 0xB7B80 */
int hpgof_view_2d_begin(uint32_t ret);            /* before the shader-constant upload 0x29C370; 1: restore after */
void hpgof_view_2d_end(void);
#endif
