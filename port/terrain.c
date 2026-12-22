/* OpenDemolition's port: the ground of an arena.
 *
 * The ground is a map of square cells, one unit wide. For each cell the game has one word: how far
 * down its first corner is, how light, which texture lies on the cell and which way round, and
 * along which diagonal it is folded into two triangles. 64 by 64 cells make a block, and a table of
 * pointers says which block lies where. Empty places share one flat block.
 *
 * To draw it, the game works out which part of the map the camera can see, a polygon on the map, and
 * goes through that row by row: a row is all cells with the same x. The corners are put on the
 * screen two at a time, those at x and at x + 1 for the same z, which is an edge between two cells.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"

/* ---- the map ----------------------------------------------------------------------------------------- */

#define BLOCKS       0x8C1F6580u                    /* [x / 64][z / 64], with a border of flat blocks */
#define FLAT_BLOCK   0x8C1ECA00u
#define LOADED       0x8C1F7660u                    /* up to 64 blocks by number: the flat one, then the arena's own */
#define MAP_SIZE     0x8C1F1A48u                    /* 16 bits */
#define LIQUID       0x8C1F1A70u                    /* the height of water or lava */
#define LIQUID_TOO   0x8C1EC9E4u
#define GROUNDS      0x8C1F2AC0u                    /* struct ground, one for each kind */

/* Whether only part of the map is to be drawn, and which: */
#define CLIPPED      0x8C1F1A60u
#define CLIP_FROM_X  0x8C1F824Cu
#define CLIP_TO_X    0x8C1F90ACu
#define CLIP_FROM_Z  0x8C1F1A40u
#define CLIP_TO_Z    0x8C1F5EC4u

struct block {
    uint32_t cells[64][64];                         /* [x][z] */
    uint8_t ground[64][64];                         /* what the cell is made of */
};
struct ground {
    uint32_t unknown[4];
    uint8_t texture;
    uint8_t unknown_too[13];
    int16_t flags;                                  /* 1: a hole, 2: folded along the other diagonal */
    uint32_t turn;
    uint32_t unknown_three[4];
};
_Static_assert(sizeof(struct block) == 0x5000 && sizeof(struct ground) == 52, "the ground");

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
static uint32_t cell_at(int32_t x, int32_t z) {
    uint32_t block = *VIEW(uint32_t, BLOCKS + (uint32_t)(x / 64 * 128 + z / 64 * 4));
    return block + (uint32_t)(x % 64 * 256 + z % 64 * 4);
}

/* ---- loading ------------------------------------------------------------------------------------------- */

/* 0x8C058B00: gives back the blocks of the last arena */
static void free_blocks(kr_ctx *c) {
    ENTER(0x8c058b00u);
    for (uint32_t at = LOADED + 4u, left = 63; left; left--, at += 4u) {
        uint32_t block = *VIEW(uint32_t, at);
        if (block) {
            swd_free(c, block);
            *EDIT(uint32_t, at) = 0;
        }
        if (left > 1) SPEND(9);
    }
}
PORT(8c058b00) { free_blocks(c); }

/* 0x8C058B40: no arena yet: the flat block everywhere */
static void clear_map(kr_ctx *c) {
    ENTER(0x8c058b40u);
    *EDIT(float, LIQUID) = 0.0f;
    *EDIT(float, LIQUID_TOO) = 0.0f;
    *EDIT(int16_t, MAP_SIZE) = 64;
    *EDIT(uint32_t, LOADED) = FLAT_BLOCK;
    for (uint32_t at = LOADED + 4u, left = 63; left; left--, at += 4u) {
        uint32_t block = *VIEW(uint32_t, at);
        if (block) {
            swd_free(c, block);
            *EDIT(uint32_t, at) = 0;
        }
        if (left > 1) SPEND(9);
    }
    struct block *flat = EDIT(struct block, FLAT_BLOCK);
    for (int x = 0; x < 64; x++) {
        if (x) SPEND(34);
        for (int z = 0; z < 64; z++) {
            if (z) SPEND(17);
            flat->ground[x][z] = 0;
            flat->cells[x][z] = 1535;
        }
    }
    for (int x = -1; x <= 32; x++) {
        if (x >= 0) SPEND(15);
        for (int z = 0; z < 32; z++) {
            if (z) SPEND(4);
            *EDIT(uint32_t, BLOCKS + (uint32_t)(x * 128 + z * 4)) = FLAT_BLOCK;
        }
    }
}
PORT(8c058b40) { clear_map(c); }

static uint16_t big_endian(const uint8_t *data) { return (uint16_t)(data[0] << 8 | data[1]); }

/* 0x8C06FFA0: takes in a block from the arena's file: for each cell its height, its light and its kind of ground */
static void load_block(kr_ctx *c, uint32_t data) {
    ENTER(0x8c06ffa0u);
    uint32_t number = 0;
    while (*VIEW(uint32_t, LOADED + 4u * number) && ++number < 64) SPEND(6);
    uint32_t memory = swd_allocate(c, sizeof(struct block));
    *EDIT(uint32_t, LOADED + 4u * number) = memory;
    struct block *block = EDIT(struct block, memory);
    for (uint32_t x = 0; x < 64; x++) {
        if (x) SPEND(115);
        for (uint32_t z = 0; z < 64; z++, data += 4u) {
            if (z) SPEND(101);
            const uint8_t *from = kr_port_view(data, 4);
            const struct ground *kind = VIEW(struct ground, GROUNDS + from[3] * sizeof(struct ground));
            block->ground[x][z] = from[3];
            block->cells[x][z] = ((big_endian(from) - 512u) & HEIGHT) | (from[2] & 0xF8u) << 8 | (uint32_t)kind->texture << 16 |
                                 (kind->turn & 7u) << 24 | (kind->flags & 2 ? FOLDED : 0u) | (kind->flags & 1 ? HOLE : 0u);
        }
    }
}
PORT(8c06ffa0) { load_block(c, c->r[4]); }

static float smaller(float a, float b) { return (float)(whole(a) > whole(b) ? whole(b) : whole(a)); }
static float larger(float a, float b) { return (float)(whole(a) >= whole(b) ? whole(a) : whole(b)); }

/* 0x8C070100: lays the blocks out, by number, and notes the part of the map that is not flat */
static void lay_out_blocks(kr_ctx *c, uint32_t data) {
    ENTER(0x8c070100u);
    float *from_x = EDIT(float, CLIP_FROM_X), *to_x = EDIT(float, CLIP_TO_X);
    float *from_z = EDIT(float, CLIP_FROM_Z), *to_z = EDIT(float, CLIP_TO_Z);
    *from_x = *from_z = 2048.0f;
    *to_x = *to_z = 0.0f;
    for (uint32_t z = 0; z < 32; z++) {
        if (z) SPEND(90);
        for (uint32_t x = 0; x < 32; x++, data += 2u) {
            if (x) SPEND(82);
            uint32_t number = big_endian(kr_port_view(data, 2));
            *EDIT(uint32_t, BLOCKS + x * 128u + z * 4u) = *VIEW(uint32_t, LOADED + 4u * number);
            if (!number) continue;
            *from_x = smaller((float)x * 64.0f, *from_x);
            *to_x = larger((float)(x + 1u) * 64.0f, *to_x);
            *from_z = smaller((float)z * 64.0f, *from_z);
            *to_z = larger((float)(z + 1u) * 64.0f, *to_z);
        }
    }
}
PORT(8c070100) { lay_out_blocks(c, c->r[4]); }

/* ---- where things stand on it -------------------------------------------------------------------------- */

/* 0x8C058D40: the height of a corner of the map: how far down it is */
static float corner_height(kr_ctx *c, uint32_t x, uint32_t z) {
    ENTER(0x8c058d40u);
    uint32_t block = *VIEW(uint32_t, BLOCKS + (x >> 6 << 7) + (z >> 6 << 2));
    return (float)(*VIEW(uint32_t, block + (x & 63u) * 256u + (z & 63u) * 4u) & HEIGHT);
}
PORT(8c058d40) { kr_setf(c, 0, corner_height(c, c->r[4], c->r[5])); }

/* 0x8C058CC0: how light the ground is at a place */
static uint32_t shade_at(kr_ctx *c, float x, float z) {
    ENTER(0x8c058cc0u);
    int32_t cell_x = whole(swd_floor(c, x)), cell_z = whole(swd_floor(c, z));
    return (*VIEW(uint32_t, cell_at(cell_x, cell_z)) & SHADE) >> 11;
}
PORT(8c058cc0) { c->r[0] = shade_at(c, kr_f(c, 4), kr_f(c, 5)); }

/* 0x8C058DA0: the height of the ground at a place: on the plane of the cell's near triangle or of its far one */
static float height_at(kr_ctx *c, float x, float z) {
    ENTER(0x8c058da0u);
    int32_t cell_x = whole(swd_floor(c, x)), cell_z = whole(swd_floor(c, z));
    float in_z = z - (float)cell_z, in_x = x - (float)cell_x, height;
    if (1.0f > in_x + in_z) {
        float here = corner_height(c, (uint32_t)cell_x, (uint32_t)cell_z);
        float next_x = corner_height(c, (uint32_t)cell_x + 1u, (uint32_t)cell_z);
        float next_z = corner_height(c, (uint32_t)cell_x, (uint32_t)cell_z + 1u);
        height = in_x * (next_x - here) + in_z * (next_z - here) + here;
    } else {
        float across = corner_height(c, (uint32_t)cell_x + 1u, (uint32_t)cell_z + 1u);
        float next_z = corner_height(c, (uint32_t)cell_x, (uint32_t)cell_z + 1u);
        float next_x = corner_height(c, (uint32_t)cell_x + 1u, (uint32_t)cell_z);
        height = (1.0f - in_x) * (next_z - across) + (1.0f - in_z) * (next_x - across) + across;
    }
    return 0.03125f * height;
}
PORT(8c058da0) { kr_setf(c, 0, height_at(c, kr_f(c, 4), kr_f(c, 5))); }

/* 0x8C058F80: which way the cell's triangle faces, as long as its height over one cell asks for */
static void slope_at(kr_ctx *c, uint32_t result, float x, float z) {
    ENTER(0x8c058f80u);
    int32_t cell_x = whole(swd_floor(c, x)), cell_z = whole(swd_floor(c, z));
    uint32_t from_x = (uint32_t)cell_x, from_z = (uint32_t)cell_z;
    vector *normal = EDIT(vector, result);
    if (1.0f > (x - (float)cell_x) + (z - (float)cell_z)) {
        float here = corner_height(c, from_x, from_z);
        normal->x = corner_height(c, from_x + 1u, from_z) - here;
        normal->y = -A_CELL_WIDTH;
        normal->z = corner_height(c, from_x, from_z + 1u) - here;
    } else {
        float across = corner_height(c, from_x + 1u, from_z + 1u);
        normal->x = across - corner_height(c, from_x, from_z + 1u);
        normal->y = -A_CELL_WIDTH;
        normal->z = across - corner_height(c, from_x + 1u, from_z);
    }
}
PORT(8c058f80) {
    uint32_t result = c->r[4];
    slope_at(c, result, kr_f(c, 4), kr_f(c, 5));
    c->r[0] = result;
}

/* 0x8C059060: the same without a break from cell to cell: half a cell back, and between the slopes on either side */
static void smooth_slope_at(kr_ctx *c, uint32_t result, float x, float z) {
    ENTER(0x8c059060u);
    x -= 0.5f;
    z -= 0.5f;
    int32_t cell_x = whole(swd_floor(c, x)), cell_z = whole(swd_floor(c, z));
    uint32_t from_x = (uint32_t)cell_x, from_z = (uint32_t)cell_z;
    float in_x = x - (float)cell_x, in_z = z - (float)cell_z, out_x = 1.0f - in_x, out_z = 1.0f - in_z;
    float h00 = corner_height(c, from_x, from_z), h10 = corner_height(c, from_x + 1u, from_z);
    float h01 = corner_height(c, from_x, from_z + 1u), h11 = corner_height(c, from_x + 1u, from_z + 1u);
    float h20 = corner_height(c, from_x + 2u, from_z), h21 = corner_height(c, from_x + 2u, from_z + 1u);
    vector *normal = EDIT(vector, result);
    normal->x = (out_x * (h10 - h00) + (h20 - h10) * in_x) * out_z + (out_x * (h11 - h01) + (h21 - h11) * in_x) * in_z;
    normal->y = -A_CELL_WIDTH;
    float h02 = corner_height(c, from_x, from_z + 2u), h12 = corner_height(c, from_x + 1u, from_z + 2u);
    normal->z = out_x * ((h01 - h00) * out_z + (h02 - h01) * in_z) + ((h11 - h10) * out_z + (h12 - h11) * in_z) * in_x;
}
PORT(8c059060) { smooth_slope_at(c, c->r[4], kr_f(c, 4), kr_f(c, 5)); }

/* 0x8C058EA0: what the ground is made of at a place: where its description is */
static uint32_t ground_at(kr_ctx *c, float x, float z) {
    ENTER(0x8c058ea0u);
    x *= 0.015625f;
    z *= 0.015625f;
    int32_t block_x = whole(swd_floor(c, x)), block_z = whole(swd_floor(c, z));
    uint32_t block = *VIEW(uint32_t, BLOCKS + (uint32_t)block_x * 128u + (uint32_t)block_z * 4u);
    int32_t cell_z = whole((z - (float)block_z) * 64.0f), cell_x = whole((x - (float)block_x) * 64.0f);
    uint8_t kind = *VIEW(uint8_t, block + offsetof(struct block, ground) + (uint32_t)(cell_z + cell_x * 64));
    return GROUNDS + kind * 52u;
}
PORT(8c058ea0) { c->r[0] = ground_at(c, kr_f(c, 4), kr_f(c, 5)); }

/* 0x8C058F40 */
static uint32_t ground_of_cell_at(kr_ctx *c, float x, float z) {
    ENTER(0x8c058f40u);
    int32_t cell_x = whole(swd_floor(c, x)), cell_z = whole(swd_floor(c, z));
    return ground_at(c, (float)cell_x, (float)cell_z);
}
PORT(8c058f40) { c->r[0] = ground_of_cell_at(c, kr_f(c, 4), kr_f(c, 5)); }

/* ---- drawing: cells ------------------------------------------------------------------------------------- */

/* The game keeps what it works with here in the operand cache's memory. */
struct corner {
    float x, y, depth;                              /* on the screen; the depth is 1 over the distance */
    uint32_t unused;
    uint32_t shade;                                 /* its colour */
    uint32_t cell_at, cell;
    uint32_t unused_too;
};
struct edge { struct corner here, across; };        /* at x and at x + 1 */

struct drawing {
    struct edge edges[3];
    float distance;                                 /* of the screen */
    struct view {
        float x, y;                                 /* the middle of the screen */
        float nearest;                              /* nothing is drawn as if it were nearer than this */
        uint32_t shades;                            /* where the 32 colours of the ground are, in this memory too */
        uint32_t last_vertex;                       /* the first word of a strip's last vertex */
    } view;
    int32_t texture;                                /* of the last polygon header sent */
    uint32_t queue;                                 /* the store queue to fill next */
};
struct places { uint32_t corner[4]; };              /* the corners of a texture, 16 bits for each of u and v */
#define DRAWING       0x7C001800u
#define TURNED        0x7C001000u                   /* struct places [8]: each way round */
#define SHADES        0x7C001100u
#define HEADERS       0x7C002C10u                   /* struct header, one for each texture; before them one for none */

#define VERTEX        0xE0000000u
#define LAST_VERTEX   0xF0000000u
struct vertex {                                     /* as the tile accelerator takes it: packed, 16-bit texture place */
    uint32_t control;
    float x, y, depth;
    uint32_t place, unused, shade, unused_too;
};

#define CELLS_DRAWN   0x8C0E55A8u                   /* in this frame */
#define MOST_DRAWN    0x8C0E55B0u                   /* in any */

/* What the view matrix gives is the distance, something unused, and x and y on the screen before dividing. */
static void put_on_screen(const kr_ctx *c, struct corner *k, const struct view *v, float x, float z) {
    float height = (float)((k->cell & HEIGHT) << 5), distance = turned(c, 0, x, height, z);
    float nearness = 1.0f / (distance > v->nearest ? distance : v->nearest);
    k->x = turned(c, 2, x, height, z) * nearness + v->x;
    k->y = turned(c, 3, x, height, z) * nearness + v->y;
    k->depth = nearness * 0.95f;                    /* a little further away than what stands on it */
    k->shade = *CACHE(uint32_t, v->shades + ((k->cell & SHADE) >> 11) * 4u);
}

/* 0x8C0592E0, which can also send a store queue that is ready */
static void edge_on_screen(kr_ctx *c, struct edge *e, const struct view *v, uint32_t ready, float x, float z) {
    ENTER(0x8c0592e0u);
    put_on_screen(c, &e->here, v, x, z);
    put_on_screen(c, &e->across, v, 1.0f + x, z);
    if (ready) SEND(ready);
}
PORT(8c0592e0) {
    edge_on_screen(c, CACHE(struct edge, c->r[4]), CACHE(struct view, c->r[5]), c->r[6], kr_f(c, 4), kr_f(c, 5));
}

static void fill_vertex(kr_ctx *c, uint32_t queue, uint32_t control, const struct corner *k, uint32_t place) {
    struct vertex *v = QUEUE(struct vertex, queue);
    v->control = control;
    v->x = k->x;
    v->y = k->y;
    v->depth = k->depth;
    v->place = place;
    v->shade = k->shade;
}

/* 0x8C059380: the same for the next edge while a strip's last two vertices are on their way. One is in the queue already,
 * the other is `last`. */
static void edge_on_screen_and_send(kr_ctx *c, struct edge *e, const struct view *v, uint32_t queue,
                                    const struct corner *last, float x, uint32_t place, float z) {
    ENTER(0x8c059380u);
    put_on_screen(c, &e->here, v, x, z);
    put_on_screen(c, &e->across, v, 1.0f + x, z);
    SEND(queue);
    fill_vertex(c, queue + 32u, v->last_vertex, last, place);
    SEND(queue + 32u);
}
PORT(8c059380) {
    edge_on_screen_and_send(c, CACHE(struct edge, c->r[4]), CACHE(struct view, c->r[5]), c->r[6],
                            CACHE(struct corner, c->r[7]), kr_f(c, 4), c->fr[5], kr_f(c, 6));
}

static void find_cells(struct edge *e, int32_t x, int32_t z) {
    e->here.cell_at = cell_at(x, z);
    e->here.cell = *VIEW(uint32_t, e->here.cell_at);
    e->across.cell_at = cell_at(x + 1, z);
    e->across.cell = *VIEW(uint32_t, e->across.cell_at);
}

/* 0x8C059460: one row of cells, from one z to another. Each cell is a strip of four vertices. Its two triangles meet along
 * the diagonal between the second and the third, so the strip begins at one corner or its neighbour, as the cell is
 * folded. */
static void draw_row(kr_ctx *c, int32_t from, int32_t to, int32_t x) {
    ENTER(0x8c059460u);
    struct drawing *d = CACHE(struct drawing, DRAWING);
    const struct view *view = &d->view;
    if (*VIEW(int32_t, CLIPPED)) {
        if (*VIEW(float, CLIP_FROM_X) > (float)x || !(*VIEW(float, CLIP_TO_X) > (float)x)) return;
        if (*VIEW(float, CLIP_FROM_Z) > (float)from) from = whole(*VIEW(float, CLIP_FROM_Z));
        if ((float)to > *VIEW(float, CLIP_TO_Z)) to = whole(*VIEW(float, CLIP_TO_Z));
    }
    struct edge *left = &d->edges[0], *right = &d->edges[1], *next = &d->edges[2];
    uint32_t queue = d->queue;
    int32_t texture = d->texture;
    find_cells(left, x, from);
    edge_on_screen(c, left, view, 0, (float)x, (float)from);
    find_cells(right, x, from + 1);
    edge_on_screen(c, right, view, 0, (float)x, (float)(from + 1));

    for (int32_t z = from; z <= to; z++) {
        uint32_t cell = left->here.cell;
        ++*EDIT(int32_t, CELLS_DRAWN);
        find_cells(next, x, z + 2);
        if (cell & HOLE) {
            edge_on_screen(c, next, view, 0, (float)x, (float)(z + 2));
        } else {
            if (texture != (int32_t)((cell & TEXTURE) >> 16)) {
                texture = (int32_t)((cell & TEXTURE) >> 16);
                struct header *polygon = QUEUE(struct header, queue);
                polygon[0] = *CACHE(struct header, HEADERS + (uint32_t)texture * sizeof(struct header));
                memset(&polygon[1], 0xFF, sizeof polygon[1]);
                SEND(queue);
                queue += 32u;
            }
            const uint32_t *place = CACHE(struct places, TURNED + ((cell & TURN) >> 24) * sizeof(struct places))->corner;
            int folded = (cell & FOLDED) != 0;
            fill_vertex(c, queue, VERTEX, folded ? &left->across : &left->here, place[folded ? 1 : 0]);
            SEND(queue);
            fill_vertex(c, queue + 32u, VERTEX, folded ? &left->here : &right->here, place[folded ? 0 : 2]);
            SEND(queue + 32u);
            fill_vertex(c, queue + 64u, VERTEX, folded ? &right->across : &left->across, place[folded ? 3 : 1]);
            edge_on_screen_and_send(c, next, view, queue + 64u, folded ? &right->here : &right->across, (float)x,
                                    place[folded ? 2 : 3], (float)(z + 2));
            queue += 128u;
        }
        struct edge *spare = left;
        left = right;
        right = next;
        next = spare;
        if (z < to) SPEND(422);
    }
    d->queue = queue;
    d->texture = texture;
}
PORT(8c059460) { draw_row(c, (int32_t)c->r[4], (int32_t)c->r[5], (int32_t)c->r[6]); }

/* 0x8C059B00: everything of the map inside a polygon. points[0] is its corner with the smallest x. From there one side is
 * followed forwards through the points and the other backwards, and between them lie the cells of each row. */
static void draw_inside(kr_ctx *c, const point *points, int32_t count) {
    ENTER(0x8c059b00u);
    int32_t x = whole(points[0].x), ahead = 0, back = 0;
    float end = (float)x + 1.0f;                                    /* of this row */
    float from = points[0].z, low = from, high = from;              /* z on either side at the row's end */
    point low_passed = points[0], high_passed = points[0];          /* the last corner before it */
    for (int done = 0; ; x++, end += 1.0f, from = low) {
        float to = high;
        if (end > points[ahead].x) {
            for (;;) {
                low_passed = points[ahead++];
                if (from > low_passed.z) from = low_passed.z;
                done = low_passed.x > points[ahead].x;              /* that was the corner with the largest x */
                if (done || !(end > points[ahead].x)) break;
                SPEND(27);
            }
        }
        if (end > points[back].x) {
            for (;;) {
                high_passed = points[back];
                if (high_passed.z > to) to = high_passed.z;
                back = (back ? back : count) - 1;
                done = high_passed.x > points[back].x;
                if (done || !(end > points[back].x)) break;
                SPEND(33);
            }
        }
        if (!done) {
            low = (points[ahead].z - low_passed.z) * (end - low_passed.x) / (points[ahead].x - low_passed.x) + low_passed.z;
            high = (points[back].z - high_passed.z) * (end - high_passed.x) / (points[back].x - high_passed.x) + high_passed.z;
            if (from > low) from = low;
            if (high > to) to = high;
        }
        draw_row(c, whole(from), whole(to), x);
        if (done) return;
        SPEND(134);
    }
}
PORT(8c059b00) { draw_inside(c, VIEW(point, c->r[4]), (int32_t)c->r[5]); }

/* ---- drawing: what is in sight ----------------------------------------------------------------------------- */

#define TEXTURES      0x8C1F8250u                   /* the ground's, as Kamui knows them */
#define TEXTURE_COUNT 0x8C1F1A6Cu
#define FIRST_COLOUR  0x8C1EC9F0u                   /* of their palette */
#define NO_TEXTURE    0x8C1B7800u                   /* descriptions: of a polygon without a texture, */
#define THE_GROUND    0x8C1B7740u                   /* and of the ground's */

/* 0x8C0591E0: works out the polygon header for each texture of the ground */
static void make_headers(kr_ctx *c) {
    ENTER(0x8c0591e0u);
    *CACHE(struct header, HEADERS - sizeof(struct header)) = VIEW(struct description, NO_TEXTURE)->header;
    swd_make_header(c, STRIPS, NO_TEXTURE);
    struct description *ground = EDIT(struct description, THE_GROUND);
    ground->set = 0x90002u;                         /* the three below */
    ground->palette = *VIEW(int32_t, FIRST_COLOUR) >> 4;
    ground->culling = 2;
    ground->texture = *VIEW(uint32_t, TEXTURES);
    ground->mipmap_bias = 2;
    swd_describe(c, THE_GROUND);
    for (int32_t i = 0; i < *VIEW(int32_t, TEXTURE_COUNT); i++) {
        if (i) SPEND(21);
        swd_describe_texture(c, THE_GROUND, *VIEW(uint32_t, TEXTURES + 4u * (uint32_t)i));
        *CACHE(struct header, HEADERS + (uint32_t)i * sizeof(struct header)) = ground->header;
    }
}
PORT(8c0591e0) { make_headers(c); }

#define SIGHT  64.0f                                /* how far away the ground ends */
#define TOP    -0.03125f                            /* the ground is somewhere between these two, */
#define BOTTOM 47.96875f                            /* and flat ground is at the bottom */
#define CORNER_PAIRS 0x8C0E55B4u                    /* the eight edges of a pyramid with corners 0 to 3 and its top at 4 */

/* Where the line between two corners goes through a height, seen from above. */
static point crossing(const vector *a, const vector *b, float height) {
    point p = {a->x + (b->x - a->x) * (height - a->y) / (b->y - a->y), a->z + (b->z - a->z) * (height - a->y) / (b->y - a->y)};
    return p;
}

/* What the camera sees is a pyramid. Cut off above and below where ground can be, and looked at from above, its corners are
 * these. Returns how many. */
static int32_t corners_in_sight(kr_ctx *c, point *seen) {
    const struct lens *lens = VIEW(struct lens, LENS);
    float half_width = lens->half_width * SIGHT / lens->distance, half_height = lens->half_height * SIGHT / lens->distance;
    vector corners[5];
    memcpy(c->xf, VIEW(matrix, CAMERA), sizeof(matrix));
    corners[4] = *(const vector *)(const void *)&VIEW(matrix, CAMERA)->m[12];
    for (int i = 0; i < 4; i++) {
        if (i) SPEND(37);
        float x = i & 1 ? half_width : -half_width, y = i & 2 ? half_height : -half_height;
        corners[i] = (vector){turned(c, 0, x, y, SIGHT), turned(c, 1, x, y, SIGHT), turned(c, 2, x, y, SIGHT)};
    }
    int32_t count = 0;
    for (int i = 0; i < 5; i++) {
        if (i) SPEND(19);
        if (corners[i].y > BOTTOM || TOP > corners[i].y) continue;
        seen[count++] = (point){corners[i].x, corners[i].z};
    }
    for (uint32_t i = 0; i < 8; i++) {
        if (i) SPEND(177);
        const uint8_t *pair = VIEW(uint8_t, CORNER_PAIRS + 2u * i);
        const vector *a = &corners[pair[0]], *b = &corners[pair[1]];
        if ((TOP > a->y) != (TOP > b->y)) seen[count++] = crossing(a, b, TOP);
        if ((a->y > BOTTOM) != (b->y > BOTTOM)) seen[count++] = crossing(a, b, BOTTOM);
    }
    return count;
}

/* Puts points in order around their outline, beginning with the one with the smallest x, and leaves out those inside.
 * Returns how many remain. */
static int32_t outline(kr_ctx *c, point *p, int32_t count) {
    point first = {32768.0f, 32768.0f};
    int32_t at = 0;
    for (int32_t i = 0; i < count; i++) {
        if (i) SPEND(16);
        if (!(first.x > p[i].x || (p[i].x == first.x && first.z > p[i].z))) continue;
        first = p[i];
        at = i;
    }
    p[at] = p[0];
    p[0] = first;

    /* The others by their direction from the first; of two in the same direction only the further one stays. */
    int32_t begin = 1, end = count - 1, last_swap = 0;
    for (;;) {
        int swapped = 0;
        for (int32_t i = begin; i < end;) {
            point a = p[i], b = p[i + 1];
            float side = (a.x - first.x) * (b.z - first.z) - (b.x - first.x) * (a.z - first.z);
            if (side == 0.0f) {
                int32_t from_a = whole(a.z - first.z), from_b = whole(b.z - first.z);
                int further = a.x == b.x ? (from_a < 0 ? -from_a : from_a) > (from_b < 0 ? -from_b : from_b) : a.x > b.x;
                end--;
                count--;
                for (int32_t gone = i + further; gone < count; gone++) {
                    p[gone] = p[gone + 1];
                    if (gone + 1 < count) SPEND(17);
                }
            } else {
                if (0.0f > side) {
                    p[i] = b;
                    p[i + 1] = a;
                    if (!swapped) begin = i > 2 ? i - 1 : 1;
                    swapped = 1;
                    last_swap = i;
                }
                i++;
            }
            if (i < end) SPEND(105);
        }
        end = last_swap;
        if (!swapped) break;
        SPEND(113);
    }

    /* Round the outline: whatever would turn it inwards goes. */
    int32_t kept = 0;
    for (int32_t i = 0; i < count; i++) {
        if (i) SPEND(62);
        point next = p[i];
        while (kept > 1) {
            const point *a = &p[kept - 2], *b = &p[kept - 1];
            if (!((b->z - a->z) * (next.x - b->x) > (b->x - a->x) * (next.z - b->z))) break;
            if (--kept > 1) SPEND(34);
        }
        p[kept++] = next;
    }
    return kept;
}

#define TIME_TAKEN   0x8C1B6264u                    /* by drawing the ground */
#define ALL_TURNED   0x8C1F902Cu                    /* what goes to TURNED and SHADES: 128 bytes each */
#define ALL_SHADES   0x8C1F7FC0u
#define GROUND_VIEW  0x8C1F8E58u                    /* a copy of the view, in the ground's units */

/* 0x8C059C80 */
static void draw_ground(kr_ctx *c) {
    ENTER(0x8c059c80u);
    *EDIT(uint32_t, TIME_TAKEN) = swd_timer(c);
    swd_fill(c, DRAWING, 0, 236);
    struct drawing *d = CACHE(struct drawing, DRAWING);
    const struct lens *lens = VIEW(struct lens, LENS);
    d->distance = lens->distance;
    d->view = (struct view){lens->x, lens->y, 0.001f, SHADES, LAST_VERTEX};
    make_headers(c);
    swd_copy(c, TURNED, ALL_TURNED, 128);
    swd_copy(c, SHADES, ALL_SHADES, 128);
    d->texture = -2;
    *EDIT(int32_t, CELLS_DRAWN) = 0;

    point seen[5 + 16];
    int32_t count = corners_in_sight(c, seen);
    if (!count) return;
    count = outline(c, seen, count);

    /* put_on_screen has heights in 1024ths, and wants the distance divided by 512, first, and x and y last. */
    swd_copy_blocks(c, GROUND_VIEW, VIEW_MATRIX, 4);
    float *m = EDIT(matrix, GROUND_VIEW)->m;
    for (int i = 4; i < 8; i++) m[i] *= 1.0f / 1024.0f;
    for (int row = 0; row < 16; row += 4) {
        m[row + 3] = m[row + 2] * (1.0f / 512.0f);
        c->xf[row] = kr_f_bits(m[row + 3]);
        c->xf[row + 1] = kr_f_bits(m[row + 2]);
        c->xf[row + 2] = kr_f_bits(m[row]);
        c->xf[row + 3] = kr_f_bits(m[row + 1]);
    }
    *EDIT(int32_t, 0x8C0EC9A4u) = -1;
    *EDIT(int32_t, 0x8C0EC9A8u) = -1;

    swd_make_header(c, STRIPS, THE_GROUND);
    d->queue = swd_open_strip(c, STRIPS);
    draw_inside(c, seen, count);
    int32_t drawn = *VIEW(int32_t, CELLS_DRAWN), *most = EDIT(int32_t, MOST_DRAWN);
    if (drawn > *most) *most = drawn;
    swd_close_strip(c, STRIPS, d->queue);
    uint32_t before = *VIEW(uint32_t, TIME_TAKEN);
    *EDIT(uint32_t, TIME_TAKEN) = swd_timer_between(c, before, swd_timer(c));
}
PORT(8c059c80) { draw_ground(c); }
