/* OpenDemolition's port: the glare of a light one looks into: a row of rings and discs across the screen, and a bright haze.
 *
 * Whether the light itself can be seen is read off the finished picture: it is white there.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "frame.h"
#include "objects.h"

struct ring { uint16_t texture; int16_t unknown, along, width, height; };       /* `along`: 4,096 at the light, 0 in the middle of the screen */
struct glare_kind {
    uint32_t unknown;
    uint8_t haze[3];                                /* what it adds to all colours when the light is in the middle: blue, green, red */
    uint8_t unknown_too[25];
    uint16_t count, unknown_22;
};
#define RING(kind, i) VIEW(struct ring, (kind) + 34u + 10u * (uint32_t)(i))
struct glare {
    spot at;                                        /* on the screen */
    uint32_t unknown[6];
    uint32_t kit;
    uint32_t kind;
};
_Static_assert(sizeof(struct glare) == 40, "a glare");
#define GLARES      0x8C1F9B00u                     /* struct glare[], */
#define GLARE_COUNT 0x8C1F9AFCu                     /* int32_t */
#define HAZE        0x8C1E87E4u                     /* uint32_t: what is added to all colours */

/* 0x8C05AFE0: a pixel of the picture before this one, which the screen shows now */
static uint32_t pixel_at(kr_ctx *c, int32_t x, int32_t y) {
    ENTER(0x8c05afe0u);
    FRAME(24);
    c->r[4] = IN_FRAME(0);
    c->r[5] = IN_FRAME(4);
    CALL(0x8C057B20u);                              /* where the next one and this one are in the chip's memory */
    return kr_read16(c, *VIEW(uint32_t, IN_FRAME(4)) + 2u * (uint32_t)(y * 640 + x));
}
PORT(8c05afe0) { c->r[0] = pixel_at(c, (int32_t)c->r[4], (int32_t)c->r[5]); }

/* 0x8C05B040 */
static int is_light_seen(kr_ctx *c, float x, float y) {
    ENTER(0x8c05b040u);
    FRAME(4);
    const struct window *w = VIEW(struct window, WINDOW);
    if (0.0f > x || 0.0f > y || !(w->width - 2.0f > x) || !(w->height - 2.0f > y)) return 0;
    return pixel_at(c, whole(x + 2.0f), whole(y + 2.0f)) == 0x7FFF;
}
PORT(8c05b040) { c->r[0] = (uint32_t)is_light_seen(c, kr_f(c, 4), kr_f(c, 5)); }

/* 0x8C05ADE0 */
static uint32_t with_haze(uint8_t now, int32_t nearness, uint8_t haze) {
    int32_t much = now + (int32_t)((uint32_t)(nearness * haze) >> 6);
    return 255 > much ? (uint32_t)much : 255u;
}
static void show_glare(kr_ctx *c, uint32_t at) {
    ENTER(0x8c05ade0u);
    FRAME(112);
    const struct glare *g = VIEW(struct glare, at);
    const struct glare_kind *k = VIEW(struct glare_kind, g->kind);
    float x = g->at.x - 320.0f, y = g->at.y - 240.0f, away = swd_root(c, x * x + y * y);
    if (64.0f > away) {
        int32_t nearness = 64 - whole(away);
        const uint8_t *now = VIEW(uint8_t, HAZE);
        uint32_t red = with_haze(now[2], nearness, k->haze[2]), green = with_haze(now[1], nearness, k->haze[1]);
        *EDIT(uint32_t, HAZE) = red << 16 | green << 8 | with_haze(now[0], nearness, k->haze[0]);
    }
    struct overlay o = {.size = {1.0f, 1.0f}};
    for (int32_t i = 0; i < k->count; i++) {
        if (i) SPEND(71);
        const struct ring *r = RING(g->kind, i);
        o.width = (float)r->width;
        o.height = (float)r->height;
        o.x = (float)r->along * x * 0.000244140625f + 320.0f - o.width * 0.5f;
        o.y = (float)r->along * y * 0.000244140625f + 240.0f - o.height * 0.5f;
        o.depth = (float)i * 0.10000000149011612f + 5120.0f;
        swd_show_overlay(c, GLARE, VIEW(struct kit, g->kit)->textures + 32u * r->texture, &o, 0xFFFFFFu);
    }
}
PORT(8c05ade0) { show_glare(c, c->r[4]); }

/* 0x8C05B0C0: only with one view */
void swd_show_glares(kr_ctx *c) {
    ENTER(0x8c05b0c0u);
    FRAME(32);
    int32_t *count = EDIT(int32_t, GLARE_COUNT);
    if (*VIEW(uint32_t, VIEW_COUNT) || !*count) return;
    swd_wait_for_picture(c);                        /* what is in it can hide the light */
    for (int32_t i = 0; i < *count; i++) {
        if (i) SPEND(14);
        uint32_t at = GLARES + 40u * (uint32_t)i;
        const struct glare *g = VIEW(struct glare, at);
        if (is_light_seen(c, g->at.x, g->at.y)) show_glare(c, at);
    }
    *count = 0;
}
PORT(8c05b0c0) { swd_show_glares(c); }

/* 0x8C05B160: before the things of a frame add theirs. None of the game's does. */
void swd_forget_glares(kr_ctx *c) {
    ENTER(0x8c05b160u);
    *EDIT(int32_t, GLARE_COUNT) = 0;
}
PORT(8c05b160) { swd_forget_glares(c); }
/* 0x8C05B0A0: nothing */
PORT(8c05b0a0) { ENTER(0x8c05b0a0u); }
