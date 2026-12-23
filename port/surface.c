/* OpenDemolition's port: what an arena is like to look at, as it comes from its file: its colours and its ground.
 *
 * All the pictures of the ground are square tiles of the same size, up to 256 of them, one for each kind of ground. They come
 * as one large picture, cut into textures of the chip's size.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "files.h"
#include "graphics.h"
#include "loading.h"
#include "terrain.h"

#include <string.h>

/* ---- colours ---------------------------------------------------------------------------------------------------------------------- */

#define COLOURS_OF_SHADES 0x8C1EC960u               /* uint8_t[32][4] */
#define DARKEST           0x8C1F8650u               /* The 32 shades of the ground go from this one to the sun's. */
#define NOT_USED          0x8C1F7FB8u
static const uint32_t IN_FILE[8] = {COLOUR_BEHIND, FOG_COLOUR, NOT_USED, DARKEST, SUNS_COLOUR, BEHINDS_COLOUR, ABOVES_COLOUR, FAR_COLOUR};

/* 0x8C06F1E0: a colour as one number, if its parts go up to 255 */
static uint32_t packed(kr_ctx *c, const argb *x) {
    ENTER(0x8c06f1e0u);
    return (uint32_t)whole(x->a) << 24 | ((uint32_t)whole(x->r) & 255u) << 16 | ((uint32_t)whole(x->g) & 255u) << 8 |
           ((uint32_t)whole(x->b) & 255u);
}
PORT(8c06f1e0) { c->r[0] = packed(c, VIEW(argb, c->r[4])); }

/* From 0 to 1. The game keeps them and never looks at them. */
static void keep_as_floats(uint32_t to, uint32_t colour) {
    const uint8_t *x = VIEW(uint8_t, colour);
    *EDIT(argb, to) = (argb){0.0f, (float)x[0] * (1.0f / 255.0f), (float)x[1] * (1.0f / 255.0f), (float)x[2] * (1.0f / 255.0f)};
}
static uint32_t as_number(uint32_t colour) {
    const uint8_t *x = VIEW(uint8_t, colour);
    return (uint32_t)x[0] << 16 | (uint32_t)x[1] << 8 | x[2];
}

/* 0x8C06F4C0 */
void swd_read_colours(kr_ctx *c, uint32_t data) {
    ENTER(0x8c06f4c0u);
    FRAME(112);
    for (uint32_t i = 0; i < 8; i++) memcpy(kr_port_edit(IN_FILE[i], 4), kr_port_view(data + 4u * i, 4), 4);
    *EDIT(uint8_t, NOT_USED + 3u) = 48;

    const uint8_t *from = VIEW(uint8_t, DARKEST), *to = VIEW(uint8_t, SUNS_COLOUR);
    for (int32_t i = 0; i < 32; i++) {
        if (i) SPEND(118);
        uint8_t *shade = kr_port_edit(COLOURS_OF_SHADES + 4u * (uint32_t)i, 4);
        for (int k = 0; k < 3; k++) shade[k] = (uint8_t)(from[k] + (to[k] - from[k]) * i / 31);
        shade[3] = 255;
        struct shade *s = EDIT(struct shade, SHADES_OF_GROUND + 32u * (uint32_t)i);
        s->parts = (argb){0.0f, (float)shade[0], (float)shade[1], (float)shade[2]};
        s->colour = *EDIT(uint32_t, ALL_SHADES + 4u * (uint32_t)i) = packed(c, &s->parts);
    }
    keep_as_floats(0x8C1F2278u, NOT_USED);
    keep_as_floats(0x8C1F7770u, FOG_COLOUR);
    keep_as_floats(0x8C1F7FA8u, COLOUR_BEHIND);
    keep_as_floats(0x8C1F1A4Cu, DARKEST);
    keep_as_floats(0x8C1F7760u, SUNS_COLOUR);
    keep_as_floats(0x8C1F7F98u, BEHINDS_COLOUR);
    keep_as_floats(0x8C1F2288u, ABOVES_COLOUR);
    *EDIT(uint32_t, TOP_OF_SKY) = as_number(COLOUR_BEHIND);
    *EDIT(uint32_t, FOOT_OF_SKY) = as_number(FOG_COLOUR);
}
PORT(8c06f4c0) { swd_read_colours(c, c->r[4]); }

/* ---- the ground's textures -------------------------------------------------------------------------------------------------------- */

#define WHOLE_WIDTH    0x8C1F1A5Cu                  /* int32_t: how large the one picture is, in pixels, */
#define WHOLE_HEIGHT   0x8C1F5EC0u
#define TEXTURE_WIDTH  0x8C1F2274u                  /* int32_t: and how large each texture that it became */
#define TEXTURE_HEIGHT 0x8C1F2298u
#define PALETTES_SIZE  0x8C1F7780u                  /* uint32_t: colours */

/* 0x8C06F920 */
void swd_read_ground(kr_ctx *c, uint32_t data, int32_t bytes) {
    ENTER(0x8c06f920u);
    FRAME(12);
    *EDIT(uint32_t, WHOLE_WIDTH) = swd_number_at(data);
    *EDIT(uint32_t, WHOLE_HEIGHT) = swd_number_at(data + 4u);
    *EDIT(uint32_t, TEXTURE_COUNT) = 0;
    ON_STACK(4) *EDIT(uint32_t, TEXTURE_COUNT) = swd_load_pictures(c, data + 8u, bytes - 8, FIRST_COLOUR, PALETTES_SIZE, TEXTURES);
    const struct texture *first = VIEW(struct texture, *VIEW(uint32_t, TEXTURES));
    *EDIT(int32_t, TEXTURE_WIDTH) = first->width;
    *EDIT(int32_t, TEXTURE_HEIGHT) = first->height;
}
PORT(8c06f920) { swd_read_ground(c, c->r[4], (int32_t)c->r[5]); }

/* 0x8C06F0A0: a place on a texture as a vertex has it */
static uint16_t half_of(kr_ctx *c, float place) {
    ENTER(0x8c06f0a0u);
    return (uint16_t)(kr_f_bits(place) >> 16);
}
PORT(8c06f0a0) { c->r[0] = half_of(c, kr_f(c, 4)); }

/* Eight ways round for a tile. The corners of each are half a pixel in from the edges. */
#define TURNS   0x8C0E89E8u                         /* float[8][4][2]: across and down, 0 or not */
#define CORNERS 0x8C0E8AE8u                         /* the same in pixels */
static void keep_corners(kr_ctx *c, uint16_t (*to)[2], uint32_t turn, float across, float down) {
    const float *from = kr_port_view(CORNERS + 32u * turn, 32);
    for (int corner = 0; corner < 4; corner++, from += 2) {
        to[corner][1] = half_of(c, from[0] * across);
        to[corner][0] = half_of(c, from[1] * down);
    }
}
static void work_out_turns(kr_ctx *c, float across, float down) {
    for (uint32_t turn = 0; turn < 8; turn++) {
        if (turn) SPEND(109);
        const float *from = kr_port_view(TURNS + 32u * turn, 32);
        float *to = kr_port_edit(CORNERS + 32u * turn, 32), end = (float)*VIEW(uint16_t, TILE_SIZE) - 1.5f;
        for (int i = 0; i < 8; i++) {
            if (i && !(i & 1)) SPEND(31);
            to[i] = from[i] == 0.0f ? 0.5f : end;
        }
        keep_corners(c, kr_port_edit(ALL_TURNED + 16u * turn, 16), turn, across, down);
    }
}

/* What both forms of a kind of ground have in common: six numbers and a colour */
static void keep_rest(kr_ctx *c, struct ground *g, uint32_t numbers, uint32_t colour) {
    for (uint32_t i = 0; i < 6; i++) {
        if (i) SPEND(14);
        g->numbers[i] = (int16_t)swd_half_at(numbers + 2u * i);
    }
    const uint8_t *x = kr_port_view(colour, 4);
    g->colour = (argb){(float)x[3], (float)x[0], (float)x[1], (float)x[2]};
}
static struct ground *kind_of_ground(uint32_t which) { return EDIT(struct ground, GROUNDS + (uint32_t)sizeof(struct ground) * which); }

/* 0x8C06F9E0: a TINF, which says where in the large picture each kind's tile is */
void swd_read_kinds(kr_ctx *c, uint32_t data) {
    ENTER(0x8c06f9e0u);
    FRAME(64);
    float across = 1.0f / (float)*VIEW(int32_t, TEXTURE_WIDTH), down = 1.0f / (float)*VIEW(int32_t, TEXTURE_HEIGHT);
    int32_t in_a_row = swd_quotient(c, *VIEW(int32_t, WHOLE_WIDTH), *VIEW(int32_t, TEXTURE_WIDTH));
    work_out_turns(c, across, down);
    for (uint32_t which = 0; which < 256; which++, data += 40u) {
        if (which) SPEND(181);
        struct ground *g = kind_of_ground(which);
        uint32_t x = swd_half_at(data + 2u), y = swd_half_at(data + 4u), turn = swd_half_at(data + 6u);
        uint32_t width = *VIEW(uint32_t, TEXTURE_WIDTH), column = swd_unsigned_quotient(c, x, width);
        g->texture = (uint16_t)(column + swd_unsigned_quotient(c, y * (uint32_t)in_a_row, width));
        keep_corners(c, g->corners, turn & 7u, across, down);
        g->flags = (int16_t)(turn >> 3 & 1u);
        keep_rest(c, g, data + 8u, data + 36u);
    }
}
PORT(8c06f9e0) { swd_read_kinds(c, c->r[4]); }

/* 0x8C06FCE0: an XTIN, for which each tile is a texture of its own */
void swd_read_kinds_too(kr_ctx *c, uint32_t data) {
    ENTER(0x8c06fce0u);
    FRAME(64);
    int32_t in_a_row = swd_quotient(c, *VIEW(int32_t, WHOLE_WIDTH), *VIEW(int32_t, TEXTURE_WIDTH));
    float one = 1.0f / (float)*VIEW(uint16_t, TILE_SIZE);
    work_out_turns(c, one, one);
    for (uint32_t which = 0; which < 256; which++, data += 36u) {
        if (which) SPEND(158);
        struct ground *g = kind_of_ground(which);
        const uint8_t *from = kr_port_view(data, 4);
        g->texture = (uint16_t)((from[2] & 15u) + (uint32_t)(from[2] >> 4) * (uint32_t)in_a_row);
        g->turn = from[3] & 7u;
        keep_corners(c, g->corners, g->turn, one, one);
        g->flags = (int16_t)((from[1] >> 4 & 1u) | (from[3] & 24u) >> 2);
        keep_rest(c, g, data + 4u, data + 32u);
    }
}
PORT(8c06fce0) { swd_read_kinds_too(c, c->r[4]); }
