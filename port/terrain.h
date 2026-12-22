/* OpenDemolition's port: the map of an arena, as far as others than terrain.c need it.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#ifndef SWD_TERRAIN_H
#define SWD_TERRAIN_H

#include "maths.h"

#define BLOCKS       0x8C1F6580u                    /* [x / 64][z / 64], with a border of flat blocks */
#define LIQUID       0x8C1F1A70u                    /* the height of water or lava, */
#define LIQUID_END   0x8C1EC9E4u                    /* and there is none beyond this z */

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

uint32_t swd_shade_at(kr_ctx *c, float x, float z);             /* 0 to 31 */
float swd_height_at(kr_ctx *c, float x, float z);
void swd_slope_at(kr_ctx *c, vector *normal, float x, float z);         /* as long as its height over one cell asks for */
void swd_smooth_slope_at(kr_ctx *c, vector *normal, float x, float z);  /* without a break from cell to cell */
uint32_t swd_ground_of_cell_at(kr_ctx *c, float x, float z);            /* where the description of its kind is */
#define NO_GROUND 47.96875f                         /* how far down it goes where there is none */

#endif
