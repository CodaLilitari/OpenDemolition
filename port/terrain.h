/* OpenDemolition's port: the map of an arena, as far as others than terrain.c need it.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#ifndef SWD_TERRAIN_H
#define SWD_TERRAIN_H

#include "graphics.h"

#include <stddef.h>

#define BLOCKS       0x8C1F6580u                    /* [x / 64][z / 64], with a border of flat blocks */
#define LIQUID       0x8C1F1A70u                    /* the height of water or lava, */
#define LIQUID_END   0x8C1EC9E4u                    /* and there is none beyond this z */

void swd_clear_map(kr_ctx *c);                      /* no arena yet: the same flat block everywhere */
void swd_free_blocks(kr_ctx *c);                    /* gives back those of the last arena */

/* Which part of the map belongs to the arena: floats */
#define CLIPPED     0x8C1F1A60u                     /* uint32_t: 1 if only what players can see from there is to be drawn */
#define CLIP_FROM_X  0x8C1F824Cu
#define CLIP_TO_X    0x8C1F90ACu
#define CLIP_FROM_Z  0x8C1F1A40u
#define CLIP_TO_Z    0x8C1F5EC4u

/* A kind of ground */
struct ground {
    uint16_t corners[4][2];                         /* of its tile: how far down its texture, and how far across */
    uint16_t texture;                               /* which one it is on */
    union {
        int16_t numbers[6];
        struct {
            int16_t unknown[3];
            int16_t what;                           /* 0, or something that happens to vehicles there */
            int16_t soft;                           /* A slope of it is no wall. */
            int16_t unknown_too;
        };
    };
    int16_t flags;                                  /* 1: a hole, 2: folded along the other diagonal, 4: nothing below */
    uint32_t turn;
    argb colour;                                    /* up to 255 */
};
_Static_assert(sizeof(struct ground) == 52 && offsetof(struct ground, flags) == 30, "a kind of ground");
#define GROUNDS     0x8C1F2AC0u                     /* struct ground[256] */
#define GROUND_EDGE 7                               /* what: the end of the arena */

/* A cell's word */
enum {
    HEIGHT = 0x7FFu,                                /* in 32nds of a cell's width, from the top down */
    SHADE = 31u << 11,
    TEXTURE = 255u << 16,
    TURN = 7u << 24,                                /* which way round the texture lies */
    FOLDED = 1u << 27,                              /* along the other diagonal */
    HOLE = 1u << 28                                 /* not drawn */
};
#define A_CELL_WIDTH 32.0f

/* Where the word of a cell is, by the arithmetic of the game's drawing code. */
static inline uint32_t cell_at(int32_t x, int32_t z) {
    uint32_t block = *VIEW(uint32_t, BLOCKS + (uint32_t)(x / 64 * 128 + z / 64 * 4));
    return block + (uint32_t)(x % 64 * 256 + z % 64 * 4);
}

/* The same by the arithmetic of the code of arenas, which changes the map */
static inline uint32_t swd_block_with(int32_t x, int32_t z) {
    return *VIEW(uint32_t, BLOCKS + 128u * (uint32_t)(x / 64) + 4u * (uint32_t)(z / 64));
}
static inline uint32_t swd_cell_of(int32_t x, int32_t z) {
    return swd_block_with(x, z) + 256u * (uint32_t)(x % 64) + 4u * (uint32_t)(z % 64);
}
static inline uint32_t swd_kind_of(int32_t x, int32_t z) {          /* where a byte says what kind of ground it is */
    return swd_block_with(x, z) + 0x4000u + 64u * (uint32_t)(x % 64) + (uint32_t)(z % 64);
}
static inline void swd_raise(uint32_t cell, int32_t by) {           /* down, if `by` is more than 0 */
    uint32_t *word = EDIT(uint32_t, cell);
    *word = (*word & ~HEIGHT) | (((*word & HEIGHT) + (uint32_t)by) & HEIGHT);
}

uint32_t swd_shade_at(kr_ctx *c, float x, float z);             /* 0 to 31 */
float swd_height_at(kr_ctx *c, float x, float z);
void swd_slope_at(kr_ctx *c, vector *normal, float x, float z);         /* as long as its height over one cell asks for */
void swd_smooth_slope_at(kr_ctx *c, vector *normal, float x, float z);  /* without a break from cell to cell */
uint32_t swd_ground_of_cell_at(kr_ctx *c, float x, float z);            /* where the description of its kind is */
void swd_lay_roads(kr_ctx *c, float x, float z, float radius);         /* on the ground again, where that has changed (roads.c) */
void swd_copy_ground(kr_ctx *c, uint32_t place, uint32_t piece);        /* int16_t[2] and int16_t[4], in cells */
void swd_set_water(kr_ctx *c, float height, float end);                 /* from the bottom of the map up, and how far in z (water.c) */
void swd_draw_water(kr_ctx *c);
#define NO_GROUND 47.96875f                         /* how far down it goes where there is none */

/* What it is drawn with (surface.c) */
#define TILE_SIZE     0x8C1F1A48u                   /* uint16_t: how many pixels one kind's picture has in each direction */
#define TEXTURES      0x8C1F8250u                   /* uint32_t[]: struct texture */
#define TEXTURE_COUNT 0x8C1F1A6Cu
#define FIRST_COLOUR  0x8C1EC9F0u                   /* int32_t: of their palette */
#define ALL_TURNED    0x8C1F902Cu                   /* uint16_t[8][4][2]: the corners of a tile that is a texture of its own, for */
                                                    /* each way round */
#define ALL_SHADES    0x8C1F7FC0u                   /* uint32_t[32]: colours, from the darkest to the lightest, */
#define SHADES_OF_GROUND 0x8C1F96B0u                /* struct shade[32]: and the same once more */
struct shade { argb parts; uint32_t colour, unused[3]; };                       /* parts: up to 255 */
static inline const struct shade *swd_shade(uint32_t which) { return VIEW(struct shade, SHADES_OF_GROUND + 32u * which); }

#endif
