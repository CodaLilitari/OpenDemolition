/* OpenDemolition's port: how something finds its way over the map.
 *
 * The map is divided into four squares, each of these into four again, and so on, 11 times at most. A
 * square that is all alike is not divided: it has one value, which says how hard it is to cross and on
 * which sides one can leave it. The search is the well-known one that goes on from the most promising
 * square (A*), over those squares instead of points.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "match.h"
#include "objects.h"
#include "ways.h"

#include <math.h>

#define MAP         0x8C214238u                     /* uint32_t: struct square, the whole map */
#define MAP_BITS    11                              /* it is 2,048 long and wide */
struct square {
    uint16_t up;                                    /* how many of these further up in memory the one is that it belongs to */
    uint16_t quarters[4];                           /* 0: closed; ALIKE: the rest is a value; else how many further down */
};
enum {                                              /* a value; its lowest byte is how hard this is to cross */
    ALIKE = 0x8000, FOUND = 0x4000, DONE = 0x2000,  /* the search marks where it has been, and where it need not go again */
    HAS_LINK = 0x1000,                              /* leads to another place, which is noted behind the quarters */
    SOUTH_SIDE = 0x800, NORTH_SIDE = 0x400, EAST_SIDE = 0x200, WEST_SIDE = 0x100
};

struct step {                                       /* a quarter that the search has come to */
    uint32_t next;
    uint32_t from;                                  /* struct step */
    uint32_t square;
    uint16_t x, z;                                  /* its lowest corner */
    uint8_t which, bits;                            /* which quarter; it is 1 << bits long */
    int32_t all;                                    /* what a way through here takes at least, */
    int32_t so_far;                                 /* and what it takes to get here */
};
_Static_assert(sizeof(struct square) == 10 && sizeof(struct step) == 28, "a square and a step");
#define FREE_STEPS  0x8C214460u                     /* uint32_t: a list, as the next two are */
#define TO_DO       0x8C214458u                     /* the most promising one first */
#define WAS_THERE   0x8C214454u
#define GOAL        0x8C214464u                     /* uint32_t: a step */
#define SEARCHING   0x8C21445Cu                     /* uint32_t: for how long */
#define FIRST_STEP  0x8C214468u
#define STEPS       1024u

static uint32_t down(uint32_t square, uint16_t value) { return square + (uint32_t)sizeof(struct square) * value; }
static uint16_t *quarter(uint32_t square, uint32_t which) { return &EDIT(struct square, square)->quarters[which]; }
static uint16_t value_of(const struct step *s) { return VIEW(struct square, s->square)->quarters[s->which]; }

/* Goes down to the quarter that has the place whose bits, the highest first, are left in x and z */
static uint16_t go_down(kr_ctx *c, uint32_t *square, uint32_t *which, uint32_t *bits, uint32_t x, uint32_t z, unsigned cycles) {
    for (;;) {
        *which = x >> 31 | z >> 31 << 1;
        --*bits;
        uint16_t value = VIEW(struct square, *square)->quarters[*which];
        if (!value || value & ALIKE) return value;
        *square = down(*square, value);
        x <<= 1;
        z <<= 1;
        SPEND(cycles);
    }
}

/* 0x8C07D520: the value of a place */
uint32_t swd_way_at(kr_ctx *c, float x, float z) {
    ENTER(0x8c07d520u);
    uint32_t square = *VIEW(uint32_t, MAP), which, bits = MAP_BITS;
    return go_down(c, &square, &which, &bits, (uint32_t)whole(x * 65536.0f) << 5, (uint32_t)whole(z * 65536.0f) << 5, 21);
}
PORT(8c07d520) { c->r[0] = swd_way_at(c, kr_f(c, 4), kr_f(c, 5)); }

/* 0x8C07D580: gives all quarters another value that touch a part of the map */
static void set_value(kr_ctx *c, const struct area *a, uint32_t value, uint32_t square, int32_t x, int32_t z, int32_t size) {
    ENTER(0x8c07d580u);
    FRAME(44);
    int32_t half = size >> 1;
    for (uint32_t which = 0; which < 4; which++) {
        int32_t at_x = which & 1 ? x + half : x, at_z = which & 2 ? z + half : z;
        if (which & 1 ? x + half >= a->x + a->wide : x + half <= a->x) continue;
        if (which & 2 ? z + half >= a->z + a->high : z + half <= a->z) continue;
        uint16_t *q = quarter(square, which);
        if (!*q || *q & ALIKE) *q = (uint16_t)value;
        else set_value(c, a, value, down(square, *q), at_x, at_z, half);
    }
}
PORT(8c07d580) {
    int32_t z = *VIEW(int32_t, c->r[15]), size = *VIEW(int32_t, c->r[15] + 4u);
    set_value(c, VIEW(struct area, c->r[4]), c->r[5], c->r[6], (int32_t)c->r[7], z, size);
}
void swd_set_ways(kr_ctx *c, const struct area *a, uint32_t value) {
    ENTER(0x8c07d6e0u);
    FRAME(12);
    set_value(c, a, value, *VIEW(uint32_t, MAP), 0, 0, 1 << MAP_BITS);
}
PORT(8c07d6e0) { swd_set_ways(c, VIEW(struct area, c->r[4]), c->r[5]); }

/* 0x8C07D780 and 0x8C07D7E0: look at every square, and do nothing with it */
static void look_at_all(kr_ctx *c, uint32_t square) {
    ENTER(0x8c07d780u);
    FRAME(32);
    for (uint32_t which = 0; which < 4; which++) {
        if (which) SPEND(13);
        uint16_t value = *quarter(square, which);
        if (value && !(value & ALIKE)) look_at_all(c, down(square, value));
    }
}
PORT(8c07d780) { look_at_all(c, c->r[4]); }
void swd_look_over_ways(kr_ctx *c) {
    ENTER(0x8c07d7e0u);
    FRAME(4);
    look_at_all(c, *VIEW(uint32_t, MAP));
}
PORT(8c07d7e0) { swd_look_over_ways(c); }

/* ---- steps ------------------------------------------------------------------------------------------------------- */

static uint32_t take_step(void) {
    uint32_t step = *VIEW(uint32_t, FREE_STEPS);
    if (step) *EDIT(uint32_t, FREE_STEPS) = VIEW(struct step, step)->next;
    return step;
}
static void give_step_back(uint32_t step) {
    EDIT(struct step, step)->next = *VIEW(uint32_t, FREE_STEPS);
    *EDIT(uint32_t, FREE_STEPS) = step;
}

static uint32_t set_step(uint32_t step, uint32_t square, uint32_t which, uint32_t bits, uint32_t x, uint32_t z) {
    struct step *s = EDIT(struct step, step);
    s->square = square;
    s->which = (uint8_t)which;
    s->bits = (uint8_t)bits;
    s->x = (uint16_t)(x & ~0u << bits);
    s->z = (uint16_t)(z & ~0u << bits);
    return step;
}

/* 0x8C07D880: the quarter at a place, and 0x8C07D940, from another one */
static uint32_t step_at(kr_ctx *c, int32_t x, int32_t z) {
    ENTER(0x8c07d880u);
    uint32_t step = take_step(), square = *VIEW(uint32_t, MAP), which, bits = MAP_BITS;
    if (!step) return 0;
    go_down(c, &square, &which, &bits, (uint32_t)x << 21, (uint32_t)z << 21, 22);
    return set_step(step, square, which, bits, (uint32_t)x, (uint32_t)z);
}
static uint32_t step_from(kr_ctx *c, uint32_t from, uint32_t x, uint32_t z) {
    ENTER(0x8c07d940u);
    uint32_t step = take_step();
    if (!step) return 0;
    const struct step *f = VIEW(struct step, from);
    uint32_t square = f->square, bits = f->bits + 1u, which;
    for (int32_t apart = (int32_t)((x ^ f->x) | (z ^ f->z)) >> f->bits >> 1; apart;) {      /* up to a square with both */
        uint16_t up = VIEW(struct square, square)->up;
        if (!up) return 0;                          /* It is outside, and the step is lost. */
        square -= sizeof(struct square) * up;
        bits++;
        apart >>= 1;
        if (apart) SPEND(11);
    }
    go_down(c, &square, &which, &bits, x << (32 - bits), z << (32 - bits), 22);
    return set_step(step, square, which, bits, x, z);
}
PORT(8c07d880) { c->r[0] = step_at(c, (int32_t)c->r[4], (int32_t)c->r[5]); }
PORT(8c07d940) { c->r[0] = step_from(c, c->r[4], c->r[5], c->r[6]); }

/* The open ones among the neighbours on one side, before those in `list` */
static uint32_t on_side(kr_ctx *c, uint32_t step, uint16_t side, uint32_t list) {
    const struct step *s = VIEW(struct step, step);
    uint32_t size = 1u << s->bits, x = s->x, z = s->z;
    int along_z = side == WEST_SIDE || side == EAST_SIDE, behind = side == EAST_SIDE || side == NORTH_SIDE;
    uint32_t end = (along_z ? z : x) + size;
    if (along_z) x = behind ? x + size : x - 1u;
    else z = behind ? z + size : z - 1u;
    for (;;) {
        uint32_t other = step_from(c, step, x, z);
        if (!other) return list;
        SPEND(behind ? 34 : 33);
        struct step *o = EDIT(struct step, other);
        if (value_of(o)) {
            o->next = list;
            list = other;
        }
        uint32_t next = (along_z ? o->z : o->x) + (1u << o->bits);
        if ((int32_t)next >= (int32_t)end) return list;
        if (along_z) z = next;
        else x = next;
        if (behind && along_z) x = o->x;
        if (behind && !along_z) z = o->z;
        step = other;
    }
}

/* 0x8C07DA40: a list of the quarters one can go to */
static uint32_t neighbours(kr_ctx *c, uint32_t step) {
    ENTER(0x8c07da40u);
    FRAME(36);
    const struct step *s = VIEW(struct step, step);
    uint32_t list = 0, sides = value_of(s);
    if (!sides) sides = WEST_SIDE | EAST_SIDE | SOUTH_SIDE | NORTH_SIDE;
    if (sides & WEST_SIDE) list = on_side(c, step, WEST_SIDE, list);
    if (sides & EAST_SIDE) list = on_side(c, step, EAST_SIDE, list);
    if (sides & SOUTH_SIDE) list = on_side(c, step, SOUTH_SIDE, list);
    if (sides & NORTH_SIDE) list = on_side(c, step, NORTH_SIDE, list);
    if (sides & HAS_LINK) {
        const int8_t *away = (const int8_t *)kr_port_view(s->square + 12u + 2u * s->which, 2);
        uint32_t other = step_from(c, step, (uint32_t)(s->x + away[0]), (uint32_t)(s->z + away[1]));
        if (other && value_of(VIEW(struct step, other))) {
            EDIT(struct step, other)->next = list;
            list = other;
        }
    }
    return list;
}
PORT(8c07da40) { c->r[0] = neighbours(c, c->r[4]); }

/* ---- the search ----------------------------------------------------------------------------------------------------- */

/* 0x8C07D800: puts a step where it belongs in a list that begins with the best one. Returns which is first now. */
static uint32_t insert(kr_ctx *c, uint32_t list, uint32_t step) {
    ENTER(0x8c07d800u);
    struct step *s = EDIT(struct step, step);
    uint32_t before = 0, at = list;
    while (at && VIEW(struct step, at)->all < s->all) {
        before = at;
        at = VIEW(struct step, at)->next;
        if (at) SPEND(7);
    }
    s->next = at;
    if (!before) return step;
    EDIT(struct step, before)->next = step;
    return list;
}
PORT(8c07d800) { c->r[0] = insert(c, c->r[4], c->r[5]); }

/* 0x8C07D840: takes the marks off again */
static void unmark(kr_ctx *c, uint32_t step) {
    ENTER(0x8c07d840u);
    while (step) {
        const struct step *s = VIEW(struct step, step);
        *quarter(s->square, s->which) &= (uint16_t)~(FOUND | DONE);
        step = s->next;
        if (step) SPEND(14);
    }
}
PORT(8c07d840) { unmark(c, c->r[4]); }

/* 0x8C07DD00: what it takes at least from the middle of a step to a place */
static int32_t at_least(kr_ctx *c, uint32_t step, int32_t x, int32_t z) {
    ENTER(0x8c07dd00u);
    FRAME(8);
    const struct step *s = VIEW(struct step, step);
    int32_t half = (1 << s->bits) / 2, by_x = s->x + half - x, by_z = s->z + half - z;
    return whole(swd_root(c, (float)(by_x * by_x + by_z * by_z))) * 128;
}
PORT(8c07dd00) { c->r[0] = (uint32_t)at_least(c, c->r[4], (int16_t)c->r[5], (int16_t)c->r[6]); }

/* 0x8C07DD60: begins at one place, on the way to another. If either is closed, a neighbour of it has to do. */
static uint32_t open_step_at(kr_ctx *c, const vector *place) {
    uint32_t step = step_at(c, whole(place->x), whole(place->z));
    if (value_of(VIEW(struct step, step))) return step;
    uint32_t beside = neighbours(c, step);
    if (beside) give_step_back(step);
    return beside;
}
static uint32_t begin_search(kr_ctx *c, const vector *from, const vector *to) {
    ENTER(0x8c07dd60u);
    FRAME(24);
    *EDIT(uint32_t, FREE_STEPS) = FIRST_STEP;
    for (uint32_t i = 0; i < STEPS; i++) {
        uint32_t step = FIRST_STEP + i * sizeof(struct step);
        EDIT(struct step, step)->next = i < STEPS - 1u ? step + sizeof(struct step) : 0;
        if (i && i < STEPS - 1u) SPEND(6);
    }
    uint32_t goal = open_step_at(c, to);
    if (!goal) return 0;
    uint32_t first = open_step_at(c, from);
    if (!first) return 0;
    const struct step *g = VIEW(struct step, goal);
    EDIT(struct step, first)->so_far = 0;
    /* A slip of the original: it measures from the last step there is room for, not from this one. As this one is all alone
     * in its list, that makes no difference. */
    EDIT(struct step, first)->all = at_least(c, FIRST_STEP + (STEPS - 1u) * sizeof(struct step), (int16_t)g->x, (int16_t)g->z);
    EDIT(struct step, first)->next = 0;
    EDIT(struct step, first)->from = 0;
    *EDIT(uint32_t, TO_DO) = first;
    *EDIT(uint32_t, WAS_THERE) = 0;
    *EDIT(uint32_t, GOAL) = goal;
    return 1;
}
PORT(8c07dd60) { c->r[0] = begin_search(c, VIEW(vector, c->r[4]), VIEW(vector, c->r[5])); }

static int same_quarter(uint32_t a, uint32_t b) {
    const struct step *s = VIEW(struct step, a), *t = VIEW(struct step, b);
    return s->square == t->square && s->which == t->which;
}

/* 0x8C07DE60: searches. Returns 1 when it is there, -1 if there is no way, and 0 when it has gone on for `limit`. */
enum { ALL_OR_NOTHING = 1, COUNT_STEPS = 2 };       /* how: a part of a way will not do; `limit` is steps, not time */
static int32_t search(kr_ctx *c, uint32_t limit, uint32_t how) {
    ENTER(0x8c07de60u);
    FRAME(40);
    uint32_t start = swd_timer(c), to_do = *VIEW(uint32_t, TO_DO), was_there = 0, goal = *VIEW(uint32_t, GOAL);
    int32_t result = -1;
    while (to_do) {
        int out;
        if (how & COUNT_STEPS) {
            out = --limit == 0;
        } else {
            uint32_t since = swd_timer(c) - start;
            *EDIT(uint32_t, SEARCHING) = since;
            out = since > limit;
        }
        if (out || same_quarter(to_do, goal)) {
            result = !out;
            break;
        }
        uint32_t from = to_do, next = VIEW(struct step, to_do)->next;
        uint32_t others = neighbours(c, to_do);
        to_do = next;
        while (others) {
            uint32_t step = others, *list = &to_do;
            struct step *s = EDIT(struct step, step);
            uint16_t value = value_of(s);
            others = s->next;
            s->so_far = VIEW(struct step, from)->so_far + (int32_t)((uint32_t)(uint8_t)value << s->bits);
            if (value & FOUND) {                    /* It has been here on another way. */
                if (value & DONE) list = &was_there;
                uint32_t known = *list, before = 0;
                while (!same_quarter(step, known)) {
                    if (before) SPEND(VIEW(struct step, step)->square == VIEW(struct step, known)->square ? 14 : 6);
                    before = known;
                    known = VIEW(struct step, known)->next;
                }
                give_step_back(step);
                struct step *k = EDIT(struct step, known);
                int32_t better = k->so_far - s->so_far;
                if (better <= 0) {
                    SPEND(76);
                    continue;
                }
                if (before) EDIT(struct step, before)->next = k->next;
                else *list = k->next;
                *quarter(k->square, k->which) = value & (uint16_t)~DONE;
                k->so_far = s->so_far;
                k->all -= better;
                k->from = from;
                step = known;
            } else {
                const struct step *g = VIEW(struct step, goal);
                *quarter(s->square, s->which) = value | FOUND;
                s->all = s->so_far + at_least(c, step, (int16_t)g->x, (int16_t)g->z);
                s->from = from;
            }
            to_do = insert(c, to_do, step);
            SPEND(128);
        }
        EDIT(struct step, from)->next = was_there;
        was_there = from;
        const struct step *f = VIEW(struct step, from);
        *quarter(f->square, f->which) |= FOUND | DONE;
        if (to_do) SPEND(197);
    }
    *EDIT(uint32_t, TO_DO) = to_do;
    *EDIT(uint32_t, WAS_THERE) = was_there;
    return result;
}
PORT(8c07de60) { c->r[0] = (uint32_t)search(c, c->r[4], c->r[5]); }

/* 0x8C07E080: a way is a row of points, the middles of the quarters and at last the goal. 0, 0 ends it. */
#define BY_LINK 0x8000                              /* of `x`: one gets there by the link of the point before */
struct way_point { uint16_t x, z; };
static uint32_t make_way(kr_ctx *c, const vector *to) {
    ENTER(0x8c07e080u);
    FRAME(32);
    uint32_t step = *VIEW(uint32_t, TO_DO), count = 0;
    for (uint32_t s = VIEW(struct step, step)->from; s; s = VIEW(struct step, s)->from) {
        if (count) SPEND(4);
        count++;
    }
    if (count) count--;                             /* It is at the first one already. */
    uint32_t way = swd_allocate(c, 4u * count + 8u);
    *EDIT(struct way_point, way + 4u * count + 4u) = (struct way_point){0, 0};
    *EDIT(struct way_point, way + 4u * count) = (struct way_point){(uint16_t)whole(to->x), (uint16_t)whole(to->z)};
    for (uint32_t i = count; i--;) {
        step = VIEW(struct step, step)->from;
        const struct step *s = VIEW(struct step, step);
        uint32_t half = (1u << s->bits) >> 1;
        *EDIT(struct way_point, way + 4u * i) =
            (struct way_point){(uint16_t)((s->x + half) | (value_of(s) & HAS_LINK ? BY_LINK : 0)), (uint16_t)(s->z + half)};
        if (i) SPEND(49);
    }
    return way;
}
PORT(8c07e080) { c->r[0] = make_way(c, VIEW(vector, c->r[4])); }

/* 0x8C07E1A0: all of it. Returns the way, or 0. */
uint32_t swd_find_way(kr_ctx *c, const vector *from, const vector *to, uint32_t limit, uint32_t how) {
    ENTER(0x8c07e1a0u);
    FRAME(20);
    if (!begin_search(c, from, to)) return 0;
    int32_t result = search(c, limit, how);
    unmark(c, *VIEW(uint32_t, TO_DO));
    unmark(c, *VIEW(uint32_t, WAS_THERE));
    return result > 0 || (result == 0 && !(how & ALL_OR_NOTHING)) ? make_way(c, to) : 0;
}
PORT(8c07e1a0) { c->r[0] = swd_find_way(c, VIEW(vector, c->r[4]), VIEW(vector, c->r[5]), c->r[6], c->r[7]); }

/* ---- going along one ------------------------------------------------------------------------------------------------ */

/* 0x8C092540: where the game must always go the same way, it does not look at the clock. */
static uint32_t find_soon(kr_ctx *c, const vector *from, const vector *to, uint32_t limit, uint32_t how) {
    ENTER(0x8c092540u);
    FRAME(4);
    int repeats = *VIEW(uint32_t, RECORDED) != 0;
    return swd_find_way(c, from, to, repeats ? limit >> 11 : limit, repeats ? how | COUNT_STEPS : how);
}
PORT(8c092540) { c->r[0] = find_soon(c, VIEW(vector, c->r[4]), VIEW(vector, c->r[5]), c->r[6], c->r[7]); }

/* 0x8C0922A0: has these points from now on. Returns whether there are any. */
static int32_t set_points(kr_ctx *c, uint32_t way, uint32_t points) {
    ENTER(0x8c0922a0u);
    FRAME(12);
    struct way *w = EDIT(struct way, way);
    if (w->points) swd_free(c, w->points);
    w->points = points;
    w->at = 0;
    w->state = points != 0;
    if (points) {
        w->x = (float)*VIEW(int16_t, points);
        w->z = (float)*VIEW(int16_t, points + 2u);
    }
    return w->state;
}
PORT(8c0922a0) { c->r[0] = (uint32_t)set_points(c, c->r[4], c->r[5]); }

/* 0x8C092300: goes to a place from now on, straight on if there is no way */
void swd_new_way(kr_ctx *c, uint32_t way, const vector *from, const vector *to, uint32_t limit, uint32_t how) {
    ENTER(0x8c092300u);
    FRAME(12);
    if (set_points(c, way, find_soon(c, from, to, limit, how))) return;
    struct way *w = EDIT(struct way, way);
    w->x = to->x;
    w->z = to->z;
}
PORT(8c092300) {
    swd_new_way(c, c->r[4], VIEW(vector, c->r[5]), VIEW(vector, c->r[6]), c->r[7], *VIEW(uint32_t, c->r[15]));
}

/* 0x8C092340 */
void swd_forget_way(kr_ctx *c, uint32_t way) {
    ENTER(0x8c092340u);
    FRAME(8);
    struct way *w = EDIT(struct way, way);
    if (!w->points) return;
    swd_free(c, w->points);
    w->points = 0;
}
PORT(8c092340) { swd_forget_way(c, c->r[4]); }

/* The next point, or 0 at the end */
static uint32_t next_point(struct way *w) {
    return w->state > 0 ? *VIEW(uint32_t, w->points + 4u * (uint32_t)(int32_t)++w->at) : 0;
}

/* 0x8C092360. From the second point on it has to come nearer. That was meant for links: the game looks for their mark in
 * the wrong half of a point, so it finds none, and a point behind a link is 32,768 too far to the east. */
int32_t swd_follow_way(kr_ctx *c, uint32_t object, uint32_t way, float near) {
    ENTER(0x8c092360u);
    FRAME(32);
    const matrix *at = &VIEW(struct object, object)->at;
    struct way *w = EDIT(struct way, way);
    if (w->state == 2) near = 1.0f;
    if (near > fabsf(w->x - at->m[12]) && near > fabsf(w->z - at->m[14])) {
        uint32_t next = next_point(w);
        w->state = next == 0 ? -1 : next == 0x80000000u ? 1 : 2;
        if (next) {
            if (next != 0x80000000u) next &= 0x7FFFFFFFu;
            w->x = (float)(next & 0xFFFFu);
            w->z = (float)(next >> 16);
        }
    }
    vector to = {w->x - at->m[12], 0.0f, w->z - at->m[14]};
    swd_turn_back(c, at, &to, &to);
    return (int16_t)swd_angle(c, to.x, to.z);
}
PORT(8c092360) { c->r[0] = (uint32_t)swd_follow_way(c, c->r[4], c->r[5], kr_f(c, 4)); }

/* 0x8C092480: when it goes on to the next point, it still looks at the last one for this time. */
int32_t swd_follow_way_in_world(kr_ctx *c, uint32_t object, uint32_t way, float near) {
    ENTER(0x8c092480u);
    FRAME(4);
    const matrix *at = &VIEW(struct object, object)->at;
    struct way *w = EDIT(struct way, way);
    float x = w->x - at->m[12], z = w->z - at->m[14];
    if (near > fabsf(x) && near > fabsf(z)) {
        uint32_t next = next_point(w);
        if (next) {
            w->x = (float)(next & 0xFFFFu);
            w->z = (float)(next >> 16);
        } else {
            w->state = -1;
        }
    }
    return (int16_t)swd_angle(c, x, z);
}
PORT(8c092480) { c->r[0] = (uint32_t)swd_follow_way_in_world(c, c->r[4], c->r[5], kr_f(c, 4)); }
