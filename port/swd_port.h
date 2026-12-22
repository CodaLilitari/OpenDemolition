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

#include "kr/kr_port.h"

#include <stddef.h>

typedef struct { float x, y, z; } vector;
typedef struct { float x, z; } point;               /* on the map: y points down */
typedef struct { float m[16]; } matrix;             /* rows of four; the last holds the place */

/* A float becomes a whole number as the SH-4 does it, which has an answer for every float. */
static inline int32_t whole(float f) { return (int32_t)kr_ftrc_f(f); }

/* The matrix the SH-4 multiplies vectors by is in its second bank of floats (XMTRX), and stays there
 * from one routine to the next. This is one of the four sums: x, y, z and 1 times column `n`. */
static inline float turned(const kr_ctx *c, int n, float x, float y, float z) {
    return kr_xf(c, n) * x + kr_xf(c, n + 4) * y + kr_xf(c, n + 8) * z + kr_xf(c, n + 12);
}

/* How the camera's picture is made: a screen `distance` pixels away, whose middle is at x and y. */
#define LENS 0x8C1E87A4u
struct lens { float distance, x, y, unknown[2], half_width, half_height; };
#define CAMERA      0x8C20BF74u                     /* matrix: from the camera's directions to the world's */
#define VIEW_MATRIX 0x8C20C03Cu                     /* and from the world to the picture */

/* ---- what the game was linked with (library.c) --------------------------------------------------- */

float swd_floor(kr_ctx *c, float x);
void swd_copy(kr_ctx *c, uint32_t to, uint32_t from, uint32_t bytes);           /* memmove */
void swd_fill(kr_ctx *c, uint32_t to, uint8_t byte, uint32_t bytes);            /* memset */
void swd_copy_blocks(kr_ctx *c, uint32_t to, uint32_t from, uint32_t blocks);   /* a structure of 16-byte blocks */
void swd_free(kr_ctx *c, uint32_t memory);
uint32_t swd_timer(kr_ctx *c);                                                  /* counts up */
uint32_t swd_timer_between(kr_ctx *c, uint32_t before, uint32_t after);

uint32_t swd_allocate(kr_ctx *c, uint32_t bytes);

/* ---- sending polygons (graphics.c) ----------------------------------------------------------------- */

/* The game describes a polygon to Kamui, Sega's graphics library, which makes the tile accelerator's
 * header from that. The game then sends it and the vertices itself, through the store queues. */
#define STRIPS 0x8C1B8640u
struct strips {
    uint32_t places;                                /* where the next block goes, for each of the five lists */
    uint32_t header;                                /* the header Kamui made, */
    uint32_t made;                                  /* and for which list it is, and its size: two words */
};
struct description {                                /* of a polygon; `set` says which fields count */
    uint32_t set;
    uint32_t kind, list, colour, short_places;      /* for the header's first word */
    uint32_t depth_test, culling, unknown, shading, volume, no_depth_write;             /* its second */
    uint32_t blend_source, blend_target, source_second, target_second, fog;             /* its third */
    uint32_t offset_colour, alpha, no_texture_alpha, clamp, flip, filter, super_sample;
    uint32_t mipmap_bias, texture_effect, colour_clamp;
    int32_t palette;                                /* its fourth: which sixteen colours */
    uint32_t texture;
    uint32_t unknown_too[8];
    struct header { uint32_t words[4]; } header;    /* what Kamui makes of it */
};
_Static_assert(offsetof(struct description, header) == 0x90, "a polygon's description");
void swd_describe(kr_ctx *c, uint32_t description);                     /* works out its header */
void swd_describe_texture(kr_ctx *c, uint32_t description, uint32_t texture);
void swd_make_header(kr_ctx *c, uint32_t strips, uint32_t description);
uint32_t swd_open_strip(kr_ctx *c, uint32_t strips);                    /* sends the header; the store queue to go on with */
void swd_close_strip(kr_ctx *c, uint32_t strips, uint32_t queue);       /* where the next one begins */

#endif
