/* SPDX-License-Identifier: MIT */
/* Copyright (c) 2026 sanyokkua and contributors. MIT License (see LICENSES/MIT.txt). */
#ifndef HPGOF_VIEW_H
#define HPGOF_VIEW_H
#include <stdint.h>
void hpgof_view_projection(uint32_t ret);         /* before the projection builder 0xAF460 */
void hpgof_view_cull(void);                       /* before the render camera's per-frame update 0xB7B80 */
void hpgof_view_mesh_begun(uint32_t ctx);         /* after the mesh begin 0xA8D30 (ctx: its ecx) */
void hpgof_view_text(uint32_t owner);             /* around the print 0xC7C50: its caller's return address, 0 after */
void hpgof_view_submit(uint32_t ret, uint32_t mesh);   /* before a screen-space submit */
#endif
