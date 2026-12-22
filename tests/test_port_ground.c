/* The port's ground (port/terrain.c) on a made-up arena: one block on a plain slope. No disc, no window.
 * Link with port/library.c, port/graphics.c, Katana's runtime/src/kr_{core,dev,bios,disc,aica,mixer,maple,state}.c
 * and a stand-in for every recompiled routine the port has taken the place of (tests/test_port.py writes them).
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "../port/terrain.c"

#undef NDEBUG
#include <assert.h>
#include <stdio.h>

#define ALLOCATE 0x8C0C14A0u                        /* the library's. The game puts its own around it (port/library.c): */
#define FREE     0x8C0C156Cu
#define BEHIND   32u                                /* a block begins so far behind the library's, and says so before it */
#define MEMORY   0x8C400000u                        /* where the made-up allocator puts the block */
#define FILE_AT  0x8C500000u
#define PLAN_AT  0x8C510000u
#define RESULT   0x8C520000u
void kr_runtime_init(void);

static uint32_t given_back[64];
static unsigned frees;

static void allocate(kr_ctx *c) {
    assert(c->r[4] == 0x5000u + BEHIND);
    c->r[0] = MEMORY - BEHIND;
}
static void give_back(kr_ctx *c) { given_back[frees++] = c->r[4] + BEHIND; }
static uint32_t in_use(uint32_t block) {
    uint8_t *tag = kr_port_edit(block - 2u, 2);
    tag[0] = 123;
    tag[1] = BEHIND;
    return block;
}

const kr_fn_entry kr_fn_table[] = {{ALLOCATE, allocate}, {FREE, give_back}};
const uint32_t kr_fn_count = 2;
const kr_fn_entry kr_continuation_table[] = {{0, 0}};
const uint32_t kr_continuation_count = 0;

static void write_big_endian(uint32_t at, uint32_t value) {
    uint8_t *to = kr_port_edit(at, 2);
    to[0] = (uint8_t)(value >> 8);
    to[1] = (uint8_t)value;
}

static kr_ctx *with(float x, float z) {
    static kr_ctx c;
    c = (kr_ctx){0};
    c.r[4] = RESULT;
    c.r[15] = 0x8CFF0000u;
    kr_setf(&c, 4, x);
    kr_setf(&c, 5, z);
    return &c;
}

int main(void) {
    kr_runtime_init();
    kr_ctx *c = with(0, 0);

    /* No arena: whatever was loaded goes back, and the ground is level everywhere. */
    *EDIT(uint32_t, LOADED + 4u * 3) = in_use(0x8C600000u);
    *EDIT(uint32_t, LOADED + 4u * 63) = in_use(0x8C610000u);
    port_8c058b40(c);
    assert(frees == 2 && given_back[0] == 0x8C600000u && given_back[1] == 0x8C610000u);
    assert(*VIEW(uint32_t, LOADED) == FLAT_BLOCK && !*VIEW(uint32_t, LOADED + 4u * 3) && !*VIEW(uint32_t, LOADED + 4u * 63));
    port_8c058da0(c = with(700.3f, 57.9f));
    assert(kr_f(c, 0) == 1535.0f / 32.0f);
    puts("Without an arena the ground is level");

    /* A block that goes down 3 to a cell one way and 5 the other, light by x, of four kinds of ground */
    for (uint32_t kind = 0; kind < 4; kind++) {
        struct ground *g = EDIT(struct ground, GROUNDS + kind * 52u);
        g->texture = (uint8_t)(10 + kind);
        g->turn = kind;
        g->flags = (int16_t)kind;
    }
    for (uint32_t x = 0; x < 64; x++)
        for (uint32_t z = 0; z < 64; z++) {
            uint32_t at = FILE_AT + (x * 64u + z) * 4u;
            write_big_endian(at, 512u + 3u * x + 5u * z);
            *EDIT(uint8_t, at + 2u) = (uint8_t)((x & 31u) << 3);
            *EDIT(uint8_t, at + 3u) = (uint8_t)((x + z) & 3u);
        }
    c->r[4] = FILE_AT;
    port_8c06ffa0(c);
    assert(*VIEW(uint32_t, LOADED + 4u) == MEMORY);
    for (uint32_t place = 0; place < 32 * 32; place++) write_big_endian(PLAN_AT + 2u * place, place == 2u * 32u + 1u);
    c->r[4] = PLAN_AT;
    port_8c070100(c);                               /* the block lies at x 64 to 128, z 128 to 192 */
    assert(*VIEW(float, CLIP_FROM_X) == 64.0f && *VIEW(float, CLIP_TO_X) == 128.0f);
    assert(*VIEW(float, CLIP_FROM_Z) == 128.0f && *VIEW(float, CLIP_TO_Z) == 192.0f);
    uint32_t cell = *VIEW(uint32_t, cell_at(64 + 7, 128 + 3));
    assert(cell == ((3u * 7u + 5u * 3u) | 7u << 11 | 12u << 16 | 2u << 24 | FOLDED));     /* 7 + 3 is kind 2 */
    puts("A block is taken in and laid out");

    for (uint32_t i = 0; i < 4000; i++) {
        float x = 1.0f + (float)(i * 37u % 60u) + (float)(i % 16u) / 16.0f;
        float z = 1.0f + (float)(i * 11u % 60u) + (float)(i / 16u % 16u) / 16.0f;
        port_8c058da0(c = with(64.0f + x, 128.0f + z));
        assert(kr_f(c, 0) == (3.0f * x + 5.0f * z) / 32.0f);
        const vector *slope = VIEW(vector, RESULT);
        port_8c058f80(c = with(64.0f + x, 128.0f + z));
        assert(c->r[0] == RESULT && slope->x == 3.0f && slope->y == -32.0f && slope->z == 5.0f);
        *EDIT(vector, RESULT) = (vector){0};
        port_8c059060(c = with(64.0f + x, 128.0f + z));
        assert(slope->x == 3.0f && slope->y == -32.0f && slope->z == 5.0f);
        port_8c058cc0(c = with(64.0f + x, 128.0f + z));
        assert(c->r[0] == ((uint32_t)x & 31u));
        uint32_t kind = ((uint32_t)x + (uint32_t)z) & 3u;
        port_8c058ea0(c = with(64.0f + x, 128.0f + z));
        assert(c->r[0] == GROUNDS + kind * 52u);
        port_8c058f40(c = with(64.0f + x, 128.0f + z));
        assert(c->r[0] == GROUNDS + kind * 52u);
    }
    puts("Height, slope, light and kind at 4,000 places");

    frees = 0;
    port_8c058b00(c);
    assert(frees == 1 && given_back[0] == MEMORY && !*VIEW(uint32_t, LOADED + 4u) && *VIEW(uint32_t, LOADED) == FLAT_BLOCK);
    puts("Leaving the arena gives the block back");
    return 0;
}
