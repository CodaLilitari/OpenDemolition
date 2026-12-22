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
uint32_t swd_text_length(kr_ctx *c, uint32_t text);                             /* strlen */
void swd_copy_blocks(kr_ctx *c, void *to, const void *from, uint32_t blocks);   /* a structure of 16-byte blocks */
void swd_free(kr_ctx *c, uint32_t memory);
int32_t swd_random(kr_ctx *c);                                                  /* 0 to 32,767 */
int32_t swd_quotient(kr_ctx *c, int32_t a, int32_t b);
uint32_t swd_unsigned(kr_ctx *c, float f);
float swd_remainder(kr_ctx *c, float a, float b);
void swd_print(kr_ctx *c, uint32_t to, uint32_t format, uint32_t count, const uint32_t *arguments);       /* sprintf */
uint32_t swd_timer(kr_ctx *c);                                                  /* counts up */
uint32_t swd_timer_between(kr_ctx *c, uint32_t before, uint32_t after);

/* Keeps interrupts away for a while */
static inline uint32_t swd_block(kr_ctx *c) {
    uint32_t before = kr_get_sr(c);
    kr_set_sr(c, before | 0xF0u);
    return before & 0xF0u;
}
static inline void swd_unblock(kr_ctx *c, uint32_t before) { kr_set_sr(c, (kr_get_sr(c) & ~0xF0u) | before); }

uint32_t swd_allocate(kr_ctx *c, uint32_t bytes);
uint32_t swd_allocate_cleared(kr_ctx *c, uint32_t count, uint32_t bytes);
uint32_t swd_reallocate(kr_ctx *c, uint32_t memory, uint32_t bytes);                  /* realloc */

#endif
