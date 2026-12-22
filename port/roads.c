/* OpenDemolition's port: roads, and what stands where they meet.
 *
 * An arena can have a net of roads. Each road is a band of points in pairs, left and right, that lies
 * on the ground and is as light as the ground is there. It is drawn as one strip. The game has no
 * help from the hardware against what comes too close to the eye, so it cuts the band there itself.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "curves.h"
#include "terrain.h"

#include <math.h>

struct road_point { vector place; float shade; };   /* from the road's middle, and one of the ground's 32 shades */
struct road {
    uint32_t next, previous;
    uint32_t texture;                               /* where it is noted down */
    vector middle;
    float radius;
    int32_t last;                                   /* the number of its last pair */
    struct road_point pairs[][2];
};
_Static_assert(offsetof(struct road, pairs) == 32 && sizeof(struct road_point) == 16, "a road");

#define ROADS            0x8C21C5E4u                /* the first of a list */
#define ROAD             0x8C1B78C0u                /* struct description */
#define SHADES           0x8C1F96C0u                /* 32 bytes for each of the ground's: the first four are its colour */
#define ACROSS           0x8C0E935Cu                /* float[2]: where the left and the right are on the texture */
#define SCALE_AT_CUT     0x8C0E9364u                /* float */
#define TOO_NEAR         0.01f                      /* from the eye */
#define FAR_OFF          64.0f                      /* nothing is shown beyond that */

/* The game works in the operand cache's memory. */
struct seen { float x, y, distance, unused; };      /* by the camera, */
struct shown { float x, y, depth, distance; };      /* and on the screen */
#define SEEN  0x7C002000u
#define SHOWN 0x7C001000u

/* 0x8C090800 */
static void show_points(kr_ctx *c, const lens *l, uint32_t points, uint32_t seen, uint32_t shown, uint32_t end, const spot *middle) {
    ENTER(0x8c090800u);
    for (;;) {
        float at[4];
        swd_through(l, &VIEW(struct road_point, points)->place, at);
        float shrink = 1.0f / at[0];
        *CACHE(struct seen, seen) = (struct seen){at[2], at[3], at[1], middle->x};
        *CACHE(struct shown, shown) = (struct shown){shrink * at[2] + middle->x, shrink * at[3] + middle->y, shrink * 0.99f, at[1]};
        points += 16u;
        seen += 16u;
        shown += 16u;
        if (points >= end) break;
        SPEND(28);
    }
}
PORT(8c090800) {
    lens l;
    memcpy(&l, c->xf, sizeof l);
    show_points(c, &l, c->r[4], c->r[5], c->r[6], c->r[7], &(spot){kr_f(c, 4), kr_f(c, 5)});
}

/* What a band looks like from one of its points on: the points come left, right, left, right, and `side` says which
 * this one is. `along` is how far along the texture it is. */
struct place_on_road { uint32_t point, seen, shown, side; float along; };

static uint32_t shade_of(const struct place_on_road *p, uint32_t i) {
    return SHADES + ((uint32_t)whole(VIEW(struct road_point, p->point + 16u * i)->shade) << 5);
}
static float across(uint32_t side) { return *VIEW(float, ACROSS + 4u * (side & 1u)); }

/* 0x8C090A40: a point as it is. Below zero: the last of a strip. */
static uint32_t send_point(kr_ctx *c, uint32_t queue, uint32_t shown, uint32_t side, int32_t point, float along, float shade) {
    ENTER(0x8c090a40u);
    uint32_t i = (uint32_t)(point < 0 ? -point : point);
    const struct shown *s = CACHE(struct shown, shown + 16u * i);
    struct vertex *v = QUEUE(struct vertex, queue);
    v->control = point < 0 ? LAST_VERTEX : VERTEX;
    v->x = s->x;
    v->y = s->y;
    v->depth = s->depth;
    v->texture.at = (spot){across(i + side), (float)((i + side) >> 1) + along};
    v->colour = *VIEW(uint32_t, SHADES + ((uint32_t)whole(shade) << 5));
    SEND(queue);
    return queue + 32u;
}
PORT(8c090a40) { c->r[0] = send_point(c, c->r[4], c->r[5], c->r[6], (int32_t)c->r[7], kr_f(c, 4), kr_f(c, 5)); }

/* 0x8C090860: where the line from one point to another becomes too near. It takes the middle of the whole screen for
 * the middle of the picture, even if that has only a part of the screen. */
static uint32_t send_cut(kr_ctx *c, uint32_t queue, const struct place_on_road *p, int32_t from, int32_t to) {
    ENTER(0x8c090860u);
    uint32_t end = (uint32_t)(to < 0 ? -to : to), start = (uint32_t)from;
    const struct seen *a = CACHE(struct seen, p->seen + 16u * start), *b = CACHE(struct seen, p->seen + 16u * end);
    float part = (TOO_NEAR - a->distance) / (b->distance - a->distance), scale = *VIEW(float, SCALE_AT_CUT);
    struct vertex *v = QUEUE(struct vertex, queue);
    v->control = to < 0 ? LAST_VERTEX : VERTEX;
    v->x = (part * (b->x - a->x) + a->x) * scale + 320.0f;
    v->y = (part * (b->y - a->y) + a->y) * scale + 240.0f;
    v->depth = scale * 1.05f;
    const uint8_t *at_start = VIEW(uint8_t, shade_of(p, start)), *at_end = VIEW(uint8_t, shade_of(p, end));
    v->colour = 0;
    for (int i = 0; i < 3; i++)
        v->colour |= (uint32_t)(uint8_t)(whole((float)(at_end[i] - at_start[i]) * part) + at_start[i]) << 8 * i;
    float along_start = p->along + (float)((start + p->side) >> 1), along_end = p->along + (float)((end + p->side) >> 1);
    float across_start = across(start + p->side);
    v->texture.at.y = part * (along_end - along_start) + along_start;
    v->texture.at.x = part * (across(end + p->side) - across_start) + across_start;
    SEND(queue);
    return queue + 32u;
}
PORT(8c090860) {
    struct place_on_road p = {c->r[6], c->r[5], 0, c->r[7], kr_f(c, 4)};
    c->r[0] = send_cut(c, c->r[4], &p, *VIEW(int32_t, c->r[15]), *VIEW(int32_t, c->r[15] + 4u));
}

/* What remains of a triangle of the band when some of its points are too near: 1 for the first, 2 for the second, 4
 * for the third. Each vertex is a point (AS_IT_IS, which) or the end of a line from one to another. The first table is
 * for triangles that begin on the left, the other for those that begin on the right, which turn the other way. */
#define AS_IT_IS (-1)
static const struct corner { int8_t from, to; } left_over[2][8][4] = {
    {
        [1] = {{0, 1}, {AS_IT_IS, 1}, {0, 2}, {AS_IT_IS, -2}},
        [2] = {{AS_IT_IS, 0}, {0, 1}, {AS_IT_IS, 2}, {1, -2}},
        [3] = {{0, 2}, {1, 2}, {AS_IT_IS, -2}},
        [4] = {{AS_IT_IS, 0}, {AS_IT_IS, 1}, {0, 2}, {1, -2}},
        [5] = {{0, 1}, {AS_IT_IS, 1}, {1, -2}},
        [6] = {{AS_IT_IS, 0}, {0, 1}, {0, -2}},
    }, {
        [0] = {{AS_IT_IS, 0}, {AS_IT_IS, 2}, {AS_IT_IS, -1}},
        [1] = {{0, 1}, {0, 2}, {AS_IT_IS, 1}, {AS_IT_IS, -2}},
        [2] = {{0, 1}, {AS_IT_IS, 0}, {1, 2}, {AS_IT_IS, -2}},
        [3] = {{1, 2}, {0, 2}, {AS_IT_IS, -2}},
        [4] = {{AS_IT_IS, 1}, {AS_IT_IS, 0}, {1, 2}, {0, -2}},
        [5] = {{AS_IT_IS, 1}, {0, 1}, {1, -2}},
        [6] = {{0, 1}, {AS_IT_IS, 0}, {0, -2}},
    },
};

static uint32_t send_left_over(kr_ctx *c, uint32_t queue, const struct place_on_road *p, const struct corner *corners) {
    for (int i = 0;; i++) {
        int from = corners[i].from, to = corners[i].to;
        if (from == AS_IT_IS) {
            float shade = VIEW(struct road_point, p->point + 16u * (uint32_t)(to < 0 ? -to : to))->shade;
            queue = send_point(c, queue, p->shown, p->side, to, p->along, shade);
        } else {
            queue = send_cut(c, queue, p, from, to);
        }
        if (to < 0) return queue;
    }
}

/* A vertex of the strip where nothing is too near */
static void send_plain(kr_ctx *c, uint32_t queue, uint32_t control, const struct place_on_road *p, uint32_t i, uint32_t side) {
    const struct shown *s = CACHE(struct shown, p->shown + 16u * i);
    struct vertex *v = QUEUE(struct vertex, queue);
    v->control = control;
    v->x = s->x;
    v->y = s->y;
    v->depth = s->depth;
    v->texture.at = (spot){across(side), p->along};
    v->colour = *VIEW(uint32_t, shade_of(p, i));
    SEND(queue);
}

/* 0x8C090AC0. Returns the next queue. */
static uint32_t draw_road(kr_ctx *c, const lens *l, uint32_t queue, uint32_t road) {
    ENTER(0x8c090ac0u);
    uint32_t points = road + offsetof(struct road, pairs);
    uint32_t end = points + 32u * (uint32_t)(VIEW(struct road, road)->last + 1);
    show_points(c, l, points, SEEN, SHOWN, end, &VIEW(struct window, WINDOW)->middle);
    QUEUE(struct vertex, queue)->added = QUEUE(struct vertex, queue + 32u)->added = 0;
    struct place_on_road p = {points, SEEN, SHOWN, 0, 0.0f};
    const struct shown *first = CACHE(struct shown, SHOWN), *second = CACHE(struct shown, SHOWN + 16u);
    unsigned too_near = (TOO_NEAR > first->distance ? 2u : 0u) | (TOO_NEAR > second->distance ? 4u : 0u);
    int alone = 0;                                  /* The strip was cut off on the left. It can only go on from there. */
    while (p.point < end - 32u) {
        too_near = too_near >> 1 | (TOO_NEAR > CACHE(struct shown, p.shown + 32u)->distance ? 4u : 0u);
        if (alone) {
            if (too_near < 7) queue = send_left_over(c, queue, &p, left_over[1][too_near]);
            else SPEND(27);
            alone = 0;
        } else if (too_near) {
            if (too_near < 7) queue = send_left_over(c, queue, &p, left_over[0][too_near]);
            alone = p.side == 0;
        } else {
            send_plain(c, queue, VERTEX, &p, 0, p.side);
            queue += 32u;
        }
        if (p.side) p.along += 1.0f;
        p.point += 16u;
        p.seen += 16u;
        p.shown += 16u;
        p.side ^= 1u;
        if (p.point < end - 32u) SPEND(761);
    }
    if (!too_near) {
        send_plain(c, queue, VERTEX, &p, 0, 0);
        send_plain(c, queue + 32u, LAST_VERTEX, &p, 1, 1);
        queue += 64u;
    }
    return queue;
}
PORT(8c090ac0) {
    lens l;
    memcpy(&l, c->xf, sizeof l);
    c->r[0] = draw_road(c, &l, c->r[4], c->r[5]);
}

/* 0x8C0911E0 */
static void draw_crossing(kr_ctx *c, uint32_t crossing) {
    ENTER(0x8c0911e0u);
    const struct curve_end *x = VIEW(struct curve_end, crossing);
    if (!swd_visible(c, &x->place, *VIEW(float, x->model + 48u))) return;
    vector seen;
    swd_place(c, VIEW(matrix, VIEW_MATRIX), &x->place, &seen);
    if (!(FAR_OFF > seen.z)) return;
    matrix m;
    swd_copy_blocks(c, &m, VIEW(matrix, VIEW_MATRIX), 4);
    m.m[12] = seen.x;
    m.m[13] = seen.y;
    m.m[14] = seen.z;
    swd_draw_thing(c, x->model, &m);
}
PORT(8c0911e0) { draw_crossing(c, c->r[4]); }

/* 0x8C091440 */
void swd_draw_roads(kr_ctx *c) {
    ENTER(0x8c091440u);
    swd_make_header(c, STRIPS, ROAD);
    const struct strips *s = VIEW(struct strips, STRIPS);
    uint32_t place = s->places + 4u * *VIEW(uint32_t, s->made), queue = swd_open_queue(c, place), texture = 0;
    for (uint32_t road = *VIEW(uint32_t, ROADS), next; (next = *VIEW(uint32_t, road)) != 0; road = next) {
        const struct road *r = VIEW(struct road, road);
        if (swd_visible(c, &r->middle, r->radius)) {
            matrix seen = *VIEW(matrix, VIEW_MATRIX);
            vector middle;
            swd_place(c, &seen, &r->middle, &middle);
            if (FAR_OFF > middle.z) {
                seen.m[12] = middle.x;
                seen.m[13] = middle.y;
                seen.m[14] = middle.z;
                lens l;
                swd_make_lens(&seen, &l);
                if (*VIEW(uint32_t, r->texture) != texture) {
                    texture = *VIEW(uint32_t, r->texture);
                    EDIT(struct description, ROAD)->texture = texture;
                    swd_describe(c, ROAD);
                    swd_make_header(c, STRIPS, ROAD);
                    queue = swd_send_strip_header(c, STRIPS, queue);
                }
                queue = draw_road(c, &l, queue, road);
            }
        }
        if (*VIEW(uint32_t, next)) SPEND(93);
    }
    swd_close_queue(place, queue);
    int32_t count = *VIEW(int32_t, END_COUNT);
    for (int32_t i = 0; i < count; i++) {
        if (i) SPEND(13);
        uint32_t crossing = *VIEW(uint32_t, *VIEW(uint32_t, ENDS) + 4u * (uint32_t)i);
        if (VIEW(struct curve_end, crossing)->model) draw_crossing(c, crossing);
    }
}
PORT(8c091440) { swd_draw_roads(c); }

/* ---- on the ground --------------------------------------------------------------------------------------------- */

/* 0x8C091600: lays a road on the ground again */
static void lay_road(kr_ctx *c, uint32_t road) {
    ENTER(0x8c091600u);
    struct road *r = EDIT(struct road, road);
    for (int32_t i = 0; i <= r->last; i++) {
        if (i) SPEND(64);
        struct road_point *pair = kr_port_edit(road + offsetof(struct road, pairs) + 32u * (uint32_t)i, 32);
        for (int side = 0; side < 2; side++) {
            float x = r->middle.x + pair[side].place.x, z = r->middle.z + pair[side].place.z;
            pair[side].place.y = swd_height_at(c, x, z) - r->middle.y;
            pair[side].shade = (float)(int32_t)swd_shade_at(c, x, z);
        }
    }
}
PORT(8c091600) { lay_road(c, c->r[4]); }

/* 0x8C091700: all of them that come near a place where the ground has changed */
static void lay_roads_near(kr_ctx *c, float x, float z, float radius) {
    ENTER(0x8c091700u);
    for (uint32_t road = *VIEW(uint32_t, ROADS), next; (next = *VIEW(uint32_t, road)) != 0; road = next) {
        const struct road *r = VIEW(struct road, road);
        int32_t aside = whole(r->middle.x - x);
        float far_x = (float)(aside < 0 ? -aside : aside), far_z = fabsf(r->middle.z - z);
        if (r->radius + radius > (far_x > far_z ? far_x : far_z)) lay_road(c, road);
        if (*VIEW(uint32_t, next)) SPEND(32);
    }
}
PORT(8c091700) { lay_roads_near(c, kr_f(c, 4), kr_f(c, 5), kr_f(c, 6)); }

/* 0x8C08F6E0 */
void swd_lay_roads(kr_ctx *c, float x, float z, float radius) {
    ENTER(0x8c08f6e0u);
    lay_roads_near(c, x, z, radius);
}
PORT(8c08f6e0) { swd_lay_roads(c, kr_f(c, 4), kr_f(c, 5), kr_f(c, 6)); }

/* ---- with an arena ---------------------------------------------------------------------------------------------- */

#define ROADS_AT   0x8C21C5E0u                      /* uint32_t: memory with room for 36 bytes a road, which nobody uses */
#define ROAD_COUNT 0x8C21C5F0u                      /* int32_t */

/* 0x8C091280: makes room for so many roads, and so many places where curves end */
PORT(8c091280) {
    ENTER(0x8c091280u);
    uint32_t roads = c->r[4], ends = c->r[5];
    struct { uint32_t first, none, last; } *list = kr_port_edit(ROADS, 12);
    list->first = ROADS + 4u;
    list->none = 0;
    list->last = ROADS;
    *EDIT(uint32_t, ROAD_COUNT) = roads;
    *EDIT(uint32_t, ROADS_AT) = swd_allocate_cleared(c, roads, 36);
    *EDIT(uint32_t, END_COUNT) = ends;
    *EDIT(uint32_t, ENDS) = swd_allocate_cleared(c, ends, 4);
}

/* 0x8C0907E0 */
static void free_road(kr_ctx *c, uint32_t road) {
    ENTER(0x8c0907e0u);
    swd_free(c, road);
}
PORT(8c0907e0) { free_road(c, c->r[4]); }

/* 0x8C0912E0: with those of its curves whose other end is gone already */
static void free_end(kr_ctx *c, uint32_t end) {
    ENTER(0x8c0912e0u);
    const struct curve_end *e = VIEW(struct curve_end, end);
    for (uint32_t i = 0; i < e->count;) {
        uint32_t curve = *VIEW(uint32_t, end + (uint32_t)sizeof *e + 4u * i);
        struct curve *v = EDIT(struct curve, curve);
        int comes = v->to == end;
        if (!(comes ? v->from : v->to)) swd_free(c, curve);
        else if (comes) v->to = 0;
        else v->from = 0;
        if (++i < e->count) SPEND(35);
    }
    if (e->model) {
        swd_free(c, *VIEW(uint32_t, e->model + 20u));
        swd_free_model(c, e->model);
    }
    swd_free(c, end);
}
PORT(8c0912e0) { free_end(c, c->r[4]); }

/* 0x8C091380 */
PORT(8c091380) {
    ENTER(0x8c091380u);
    while (*VIEW(uint32_t, ROADS + 8u) != ROADS) {
        uint32_t road = *VIEW(uint32_t, ROADS);
        const struct road *r = VIEW(struct road, road);
        *EDIT(uint32_t, r->next + 4u) = r->previous;
        *EDIT(uint32_t, r->previous) = r->next;
        free_road(c, road);
        if (*VIEW(uint32_t, ROADS + 8u) != ROADS) SPEND(9);
    }
    for (int32_t i = 0; i < *VIEW(int32_t, END_COUNT);) {
        free_end(c, *VIEW(uint32_t, *VIEW(uint32_t, ENDS) + 4u * (uint32_t)i));
        if (++i < *VIEW(int32_t, END_COUNT)) SPEND(8);
    }
    uint32_t ends = *VIEW(uint32_t, ENDS);
    if (ends) swd_free(c, ends);
    for (int32_t i = *VIEW(int32_t, ROAD_COUNT); i > 1; i--) SPEND(2);          /* It goes through all roads and does nothing. */
    uint32_t roads = *VIEW(uint32_t, ROADS_AT);
    if (roads) swd_free(c, roads);
}
