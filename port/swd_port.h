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

/* ---- what the game was linked with (library.c, texts.c and memory.c) ------------------------------ */

float swd_floor(kr_ctx *c, float x);
float swd_ceiling(kr_ctx *c, float x);
float swd_remainder(kr_ctx *c, float a, float b);
float swd_logarithm(kr_ctx *c, float x);
void swd_copy(kr_ctx *c, uint32_t to, uint32_t from, uint32_t bytes);           /* memmove */
void swd_fill(kr_ctx *c, uint32_t to, uint8_t byte, uint32_t bytes);            /* memset */
void swd_copy_blocks(kr_ctx *c, void *to, const void *from, uint32_t blocks);   /* a structure of 16-byte blocks */
int32_t swd_random(kr_ctx *c);                                                  /* 0 to 32,767 */
void swd_seed(kr_ctx *c, uint32_t seed);
int32_t swd_quotient(kr_ctx *c, int32_t a, int32_t b);
uint32_t swd_unsigned_quotient(kr_ctx *c, uint32_t a, uint32_t b);
uint32_t swd_unsigned(kr_ctx *c, float f);
uint32_t swd_timer(kr_ctx *c);                                                  /* counts up */
uint32_t swd_timer_between(kr_ctx *c, uint32_t before, uint32_t after);

/* Texts end with a zero. */
uint32_t swd_text_length(kr_ctx *c, uint32_t text);
uint32_t swd_find_byte(kr_ctx *c, uint32_t text, uint8_t byte);                 /* the first one, or 0 */
uint32_t swd_find_last_byte(kr_ctx *c, uint32_t text, uint8_t byte);
void swd_copy_text(kr_ctx *c, uint32_t to, uint32_t from);
void swd_copy_some_text(kr_ctx *c, uint32_t to, uint32_t from, uint32_t room);
void swd_append(kr_ctx *c, uint32_t text, uint32_t more);
int swd_same_text(kr_ctx *c, uint32_t a, uint32_t b);
int swd_same_beginning(kr_ctx *c, uint32_t a, uint32_t b, uint32_t most);       /* so many letters of it */
int swd_same_bytes(kr_ctx *c, uint32_t a, uint32_t b, uint32_t bytes);
uint8_t swd_capital(kr_ctx *c, uint8_t letter);
int32_t swd_number_in(kr_ctx *c, uint32_t text);
void swd_print(kr_ctx *c, uint32_t to, uint32_t format, uint32_t count, const uint32_t *arguments);       /* sprintf */

/* Keeps interrupts away for a while */
static inline uint32_t swd_block(kr_ctx *c) {
    uint32_t before = kr_get_sr(c);
    kr_set_sr(c, before | 0xF0u);
    return before & 0xF0u;
}
static inline void swd_unblock(kr_ctx *c, uint32_t before) { kr_set_sr(c, (kr_get_sr(c) & ~0xF0u) | before); }

/* Memory (memory.c). What one gets begins at a multiple of 32. */
uint32_t swd_allocate(kr_ctx *c, uint32_t bytes);
uint32_t swd_allocate_cleared(kr_ctx *c, uint32_t count, uint32_t bytes);
uint32_t swd_reallocate(kr_ctx *c, uint32_t memory, uint32_t bytes);
void swd_free(kr_ctx *c, uint32_t memory);
uint32_t swd_take_memory(kr_ctx *c, uint32_t bytes);                            /* the same without what the game puts around it, */
void swd_return_memory(kr_ctx *c, uint32_t memory);                                 /* which has to come back this way */
void swd_start_memory(kr_ctx *c, uint32_t first, uint32_t bytes);
void swd_note_memory(kr_ctx *c);                    /* how much there is left, for somebody who looked into that; so */
void swd_note_texture_memory(kr_ctx *c);            /* does this for the graphics chip's own (textures.c) */

#endif
