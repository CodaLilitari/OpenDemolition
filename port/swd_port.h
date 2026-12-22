/* OpenDemolition's port: the game's own code, rewritten in C one routine at a time.
 *
 * Demolition was written in C and compiled for the SH-4, so a routine here is an ordinary C
 * function on the game's own memory. What makes it stand in for the recompiled one is Katana's
 * kr_port.h. docs/port.md has the whole method.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#ifndef SWD_PORT_H
#define SWD_PORT_H

#include "graphics.h"
#include "maths.h"

/* ---- what the game was linked with (library.c) --------------------------------------------------- */

float swd_floor(kr_ctx *c, float x);
float swd_ceiling(kr_ctx *c, float x);
void swd_copy(kr_ctx *c, uint32_t to, uint32_t from, uint32_t bytes);           /* memmove */
void swd_fill(kr_ctx *c, uint32_t to, uint8_t byte, uint32_t bytes);            /* memset */
uint32_t swd_find_byte(kr_ctx *c, uint32_t text, uint8_t byte);                 /* strchr */
void swd_copy_blocks(kr_ctx *c, void *to, const void *from, uint32_t blocks);   /* a structure of 16-byte blocks */
void swd_free(kr_ctx *c, uint32_t memory);
uint32_t swd_timer(kr_ctx *c);                                                  /* counts up */
uint32_t swd_timer_between(kr_ctx *c, uint32_t before, uint32_t after);

uint32_t swd_allocate(kr_ctx *c, uint32_t bytes);
uint32_t swd_allocate_cleared(kr_ctx *c, uint32_t bytes);

/* One file at a time. All of these take addresses. */
void swd_open(kr_ctx *c, uint32_t name);
void swd_read(kr_ctx *c, uint32_t to, uint32_t bytes);
void swd_close(kr_ctx *c);

#endif
