/* OpenDemolition's port: what becomes of an object that has no strength any more. Its kit says it: one of the pieces that
 * hang on its own is only for that, and those that hang on that one fly off, make a noise, or are effects. They can also
 * wait for a while first.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "effects.h"
#include "match.h"
#include "shots.h"
#include "sound.h"
#include "terrain.h"

enum { BECOMES = 15 };                              /* what a piece is for */
enum { MOVES_ONCE = 0, ALWAYS_BURSTS = 8, MAKES_NOISE = 9, FLIES_OFF = 13, FALLS_FIRST = 14 };       /* and those below it */
#define AT_ONCE  0xAAAAu                            /* `number` of a piece: ticks until then, or this */
#define TRAILS   0x8528u                            /* mark on a part that leaves a trail */
#define TRAIL    73u                                /* piece */

#define WAITS_TO_BURST  0x8C08DEE0u                 /* methods */
#define WAITS_TO_BECOME 0x8C08E540u
#define DEBRIS          0x8C08D780u
#define FALLING         0x8C08DB00u
#define STANDS_STILL    0x8C08D740u

/* ---- debris --------------------------------------------------------------------------------------------------------------------- */

static void fly(uint32_t object, struct part *p) {
    vector *at = swd_at(object);
    at->x += p->flies.x;
    at->y += p->flies.y;
    at->z += p->flies.z;
}
/* On the ground. Returns whether that was the last time. */
static int jump(uint32_t object, struct part *p, float height) {
    swd_at(object)->y = height;
    p->flies.y = -p->flies.y * 0.5f;
    return --p->jumps == 0;
}
/* It bounces off something: how fast, along where that faces, and twice; it does not if it goes away from it already. */
static float against(const struct part *p, const vector *normal) {
    float along = p->flies.z * normal->z + (p->flies.x * normal->x + p->flies.y * normal->y);
    return along + along;
}
static void bounce(struct part *p, const vector *normal, float by) {
    p->flies.x -= normal->x * by;
    p->flies.y -= normal->y * by;
    p->flies.z -= normal->z * by;
}

/* 0x8C08D780: a small one, a picture */
static int32_t debris(kr_ctx *c, uint32_t object, uint32_t message, uint32_t argument) {
    ENTER(0x8c08d780u);
    FRAME(16);
    struct part *p = EDIT(struct part, object);
    if (message == BEGIN) {
        p->jumps = swd_jumps_of(p->is.radius);
    } else if (message == TOUCHES) {
        swd_find_touch(c, object, argument);
        const vector *normal = &VIEW(struct touch, argument)->normal;
        float by = against(p, normal);
        if (0.0f > by) bounce(p, normal, by);
    } else if (message == TICK) {
        fly(object, p);
        p->flies.y += 0.00244140625f;
        const float *at = &p->is.at.m[12];
        float height = swd_height_at(c, at[0], at[2]);
        if (at[1] > height && jump(object, p, height)) {
            swd_delete_anywhere(c, object);
            return -1;
        }
    }
    return 0;
}
PORT(8c08d780) { c->r[0] = (uint32_t)debris(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C08D900: a large one. It turns, and pushes a vehicle that it hits. */
static int32_t spinning(kr_ctx *c, uint32_t object, uint32_t message, uint32_t argument) {
    ENTER(0x8c08d900u);
    FRAME(56);
    struct part *p = EDIT(struct part, object);
    if (message == TICK) {
        fly(object, p);
        swd_turn_a_little(c, &p->is.at, p->turns.x, p->turns.y, p->turns.z);
        if (++p->is.phase % 16 == 0) swd_straighten(c, &p->is.at);
        p->flies.y += 0.00244140625f;
        if (!(p->flies.y > 0.0f)) {
            SPEND(71);
            return 0;
        }
        float height = swd_height_under(c, object, PLACE_IN(&p->is.at), NULL, NULL);
        if (p->is.at.m[13] > height && jump(object, p, height)) {
            swd_delete_anywhere(c, object);
            return -1;
        }
    } else if (message == TOUCHES) {
        uint32_t other = VIEW(struct contact, argument)->other;
        const struct object *o = VIEW(struct object, other);
        if (o->kind != A_VEHICLE) return 0;
        swd_find_touch(c, object, argument);
        const vector *normal = &VIEW(struct touch, argument)->normal;
        float by = against(p, normal);
        if (!(0.0f > by)) return 0;
        vector push = p->flies;
        swd_push_in_world(c, other, &push, PLACE_IN(&p->is.at));
        if (o->number < 0) swd_rumble_softly(c, ~o->number, 255, A_VEHICLE, 128);
        bounce(p, normal, by);
    }
    return 0;
}
PORT(8c08d900) { c->r[0] = (uint32_t)spinning(c, c->r[4], c->r[5], c->r[6]); }

void swd_turn_somehow(kr_ctx *c, struct part *p, float each) {
    p->turns.x = (float)(uint8_t)swd_random(c) * each;
    p->turns.y = (float)(uint8_t)swd_random(c) * each;
    p->turns.z = (float)(uint8_t)swd_random(c) * each;
}

/* 0x8C08FAC0: something that hung on another flies off by itself. */
uint32_t swd_fly_off(kr_ctx *c, uint32_t object) {
    ENTER(0x8c08fac0u);
    FRAME(44);
    uint32_t there = swd_in_world(c, swd_parent(c, object));
    swd_end(c, object);
    swd_take_off(c, object);
    struct object *o = EDIT(struct object, object);
    o->kind = 7;
    o->flags = (o->flags | IS_TOLD) & ~(uint32_t)(CAN_BE_SEEN | HAS_TIMER);
    o->method = SPINNING;
    o->others[0] = o->others[1] = 0;
    object = swd_resize(c, object, sizeof(struct part));
    struct part *p = EDIT(struct part, object);
    const float *at = &p->is.at.m[12];
    p->flies = (vector){at[0] * 0.125f, at[1] * 0.125f, at[2] * 0.125f};
    swd_combine(c, VIEW(matrix, there), &p->is.at, &p->is.at);
    swd_turn_somehow(c, p, 0.000244140625f);
    p->is.place = *PLACE_IN(&p->is.at);
    p->jumps = 2;
    swd_turn(c, VIEW(matrix, there), &p->flies, &p->flies);
    swd_enter(c, object);
    return object;
}
PORT(8c08fac0) { c->r[0] = swd_fly_off(c, c->r[4]); }

/* 0x8C08DB00: something that tips over until its upper end is on the ground, or it hits something. Then it bursts. */
static int32_t falling(kr_ctx *c, uint32_t object, uint32_t message) {
    ENTER(0x8c08db00u);
    FRAME(40);
    struct object *o = EDIT(struct object, object);             /* angles: x is how fast it tips, y how fast that grows */
    if (message != TICK && message != TOUCHES) return 0;
    if (message == TICK) {
        vector end = {0.0f, -o->radius, 0.0f};
        const struct bounds *b = o->bounds ? VIEW(struct bounds, o->bounds) : NULL;
        if (b && b->kind == BOX) end = (vector){(b->is.box.low.x + b->is.box.high.x) * 0.5f, b->is.box.low.y, b->is.box.high.z};
        swd_turn_a_little(c, &o->at, o->angles.x, 0.0f, 0.0f);
        o->angles.x = o->angles.y * 0.125f + o->angles.x;
        swd_place(c, &o->at, &end, &end);
        if (swd_height_at(c, end.x, end.z) > end.y) return 0;
    }
    swd_is_not_told(c, object);
    swd_leave_wreck(c, object);
    if (o->model) return 0;
    swd_delete_anywhere(c, object);
    return -1;
}
PORT(8c08db00) { c->r[0] = (uint32_t)falling(c, c->r[4], c->r[5]); }

/* ---- a piece that is no part ------------------------------------------------------------------------------------------------------- */

/* What such a piece is, by its `shape`: a noise, or one of these */
#define NOISES        0x8C0E9338u                   /* uint8_t[], from 0x9000 on */
#define EFFECTS       0x8C0E9218u                   /* uint16_t[69], from 0x8400 on: pieces of the arena's kit */
#define FRAGMENTS     0x8C0E92A0u                   /* uint16_t[31], from 0x8500 on; from the tenth on they are sparks */
#define DIRECTIONS    0x8C0E9308u                   /* vector[4], for those */
#define BURSTS        0x8C0E92DCu                   /* uint16_t[8], from 0x8600 on */
#define FLASHES       0x8C0E92ECu                   /* uint32_t[8], from 0x8800 on: how */

static uint32_t bounds_of(uint32_t kit, const struct piece *p) {
    uint32_t all = *VIEW(uint32_t, VIEW(struct kit, kit)->pieces + 12u);
    return p->bounds < 0 ? 0 : *VIEW(uint32_t, all + 4u * (uint32_t)p->bounds);
}

static void shows(kr_ctx *c, uint32_t kit, const struct piece *p, uint32_t from) {
    uint32_t what = p->shape, place = from + 48u;
    if (what - 0x8400u <= 68) {
        uint16_t which = *VIEW(uint16_t, EFFECTS + 2u * (what - 0x8400u));
        if (which == NONE) SPEND(24);
        else swd_effect_as_large(c, place, which, bounds_of(kit, p));
    } else if (what - 0x8500u <= 30) {
        uint16_t which = *VIEW(uint16_t, FRAGMENTS + 2u * (what - 0x8500u));
        uint32_t falls = what > 0x8513u;
        if (what > 0x8509u) swd_sparks(c, from, DIRECTIONS + 12u * (falls * 2u | (what & 1u)), which, falls ? 16 : 32, falls);
        else swd_fragments(c, from, which);
    } else if (what - 0x8600u <= 7) {
        swd_burst(c, place, *VIEW(uint16_t, BURSTS + 2u * (what - 0x8600u)), 100);
    } else if (what - 0x8800u <= 7) {
        swd_flash(c, place, *VIEW(uint32_t, FLASHES + 4u * (what - 0x8800u)));
    }
}

/* 0x8C08DC40 */
static void burst_piece(kr_ctx *c, uint32_t kit, uint32_t piece, uint32_t from) {
    ENTER(0x8c08dc40u);
    FRAME(28);
    uint32_t where = VIEW(struct kit, kit)->pieces + 28u + 36u * piece;
    struct piece *p = EDIT(struct piece, where);
    uint32_t kind = p->shape >> 12;
    if (kind == FALLS_FIRST) {                      /* While it is made it must look like an ordinary one. */
        p->shape &= 0xFFFu;
        uint32_t object = swd_make(c, kit, piece, sizeof(struct object), 0);
        p->shape |= 0xE000u;
        struct object *o = EDIT(struct object, object);
        o->kind = 7;
        o->flags |= TOUCHES_SOMETHING | IS_TOLD;
        o->method = FALLING;
        swd_copy_blocks(c, &o->at, VIEW(matrix, from), 4);
        o->angles.y = 0.0029296875f;
        swd_take_radius(c, object);
        swd_enter_lists(c, object);
        return;
    }
    if (kind == MAKES_NOISE) swd_play(c, *VIEW(uint32_t, SOUNDS), *VIEW(uint8_t, NOISES + (p->shape & 0xFFu)), 1, from + 48u);
    else if (kind == ALWAYS_BURSTS) shows(c, kit, p, from);
    if (p->child != NONE) swd_scatter(c, kit, p->child, from, 0);
}
PORT(8c08dc40) { burst_piece(c, c->r[4], c->r[5] & 0xFFFFu, c->r[6]); }

/* 0x8C08DEE0: one that has waited. It is in no list but that of the timers. */
PORT(8c08dee0) {
    ENTER(0x8c08dee0u);
    FRAME(8);
    uint32_t object = c->r[4];
    if (c->r[5] == TIME_IS_UP) {
        burst_piece(c, VIEW(struct object, object)->kit, VIEW(struct object, object)->piece, object + (uint32_t)offsetof(struct object, at));
        swd_free(c, object);
    }
    c->r[0] = 0;
}

/* ---- letting go of all pieces ---------------------------------------------------------------------------------------------------- */

/* A part flies off to where it is from the middle. */
static void let_fly(kr_ctx *c, uint32_t kit, uint32_t piece, uint32_t from, const matrix *there, int32_t number) {
    const struct piece *p = VIEW(struct piece, piece);
    uint32_t object = swd_make_alone(c, kit, piece, sizeof(struct part));
    struct part *o = EDIT(struct part, object);
    if (p->shape >> 12 == FLIES_OFF && !p->number) o->turns = (vector){0.0f, 0.0f, 0.0f};
    else swd_turn_somehow(c, o, 0.00048828125f);
    o->is.kind = 7;
    o->is.flags |= NOT_WITH_TREE | IS_TOLD | (o->is.movement ? MOVES : 0) | (o->is.bounds ? 0 : GONE);
    o->is.number = (int16_t)number;
    o->is.method = o->is.flags & FACES_US ? DEBRIS : SPINNING;
    o->flies = (vector){p->place.x * 0.0625f, p->place.y * 0.0625f, p->place.z * 0.0625f};
    swd_turn(c, VIEW(matrix, from), &o->flies, &o->flies);
    swd_copy_blocks(c, &o->is.at, there, 4);
    swd_enter_lists(c, object);
    o->jumps = swd_jumps_of(o->is.radius);
    uint32_t mark = swd_piece_like(c, kit, piece, TRAILS);
    if (mark) swd_hang_on_piece(c, object, mark, swd_trail(c, *VIEW(uint32_t, KITS), TRAIL, 8));
}

/* 0x8C08DF20 */
uint32_t swd_scatter(kr_ctx *c, uint32_t kit, uint32_t piece, uint32_t from, int32_t number) {
    ENTER(0x8c08df20u);
    FRAME(116);
    uint32_t there = IN_FRAME(0);
    uint32_t chain = 0, pieces = VIEW(struct kit, kit)->pieces + 28u;
    while (piece != NONE) {
        SPEND(449);
        uint32_t where = pieces + 36u * piece, stays = 0;
        const struct piece *p = VIEW(struct piece, where);
        uint32_t kind = p->shape >> 12;
        matrix *m = EDIT(matrix, there);
        swd_matrix_of(c, m, where);
        swd_combine(c, VIEW(matrix, from), m, m);
        if (number && (p->shape & SHAPE) == SHAPE) {
            stays = swd_make(c, kit, piece, sizeof(struct object), WITH_MOVEMENT);
            if (stays) swd_put_in_place(c, stays);
        } else if (kind == MOVES_ONCE && number && p->number != (int16_t)AT_ONCE) {
            stays = swd_make(c, kit, piece, sizeof(struct object), WITH_MOVEMENT);
            swd_put_in_place(c, stays);
        } else if (kind == MOVES_ONCE || kind == FLIES_OFF) {
            let_fly(c, kit, where, from, m, number);
        } else if (kind == ALWAYS_BURSTS || kind == MAKES_NOISE || kind == FALLS_FIRST) {
            if (p->number == (int16_t)AT_ONCE || !p->number) {
                burst_piece(c, kit, piece, there);
            } else {
                uint32_t later = swd_make_empty(c, sizeof(struct object));
                struct object *l = EDIT(struct object, later);
                swd_copy_blocks(c, &l->at, m, 4);
                l->kit = kit;
                l->piece = (uint16_t)piece;
                l->method = WAITS_TO_BURST;
                swd_set_timer(c, later, (uint16_t)p->number);
            }
        }
        if (stays) {
            struct object *o = EDIT(struct object, stays);
            if (o->movement && ((p->shape & SHAPE) == SHAPE || !p->number)) o->method = STANDS_STILL;
            if (chain) {
                o->sibling = chain;
                EDIT(struct object, chain)->before = stays;
            }
            chain = stays;
        }
        piece = p->next;
    }
    return chain;
}
PORT(8c08df20) { c->r[0] = swd_scatter(c, c->r[4], c->r[5] & 0xFFFFu, c->r[6], (int32_t)c->r[7]); }

/* 0x8C08D740: a child of a wreck moves only once. Then its parent stands still. */
static int32_t stands_still(kr_ctx *c, uint32_t object, uint32_t message) {
    ENTER(0x8c08d740u);
    FRAME(8);
    if (message != REACHED) return 0;
    swd_moves_no_more(c, swd_parent(c, object));
    EDIT(struct object, object)->movement = 0;
    return -2;
}
PORT(8c08d740) { c->r[0] = (uint32_t)stands_still(c, c->r[4], c->r[5]); }

/* ---- the object itself --------------------------------------------------------------------------------------------------------------- */

/* 0x8C08E340 */
void swd_become(kr_ctx *c, uint32_t object, uint32_t kit, uint32_t piece, uint32_t children) {
    ENTER(0x8c08e340u);
    FRAME(112);
    struct object *o = EDIT(struct object, object);
    if (o->flags & MOVES) swd_moves_no_more(c, object);
    swd_strip(c, object);
    uint32_t where = VIEW(struct kit, kit)->pieces + 28u + 36u * piece;
    const struct piece *p = VIEW(struct piece, where);
    matrix m;
    swd_matrix_of(c, &m, where);
    swd_combine(c, &o->at, &m, &o->at);
    o->place = *PLACE_IN(&o->at);
    o->model = (p->shape & SHAPE) > SHAPE - 2u ? 0 : swd_make_model(c, kit, p->shape & SHAPE);
    o->movement = swd_movement_of(c, kit, piece);
    o->piece = (uint16_t)piece;
    o->child = children;
    if (children) EDIT(struct object, children)->before = object;
    o->bounds = bounds_of(kit, p);
    if (!swd_note_bounds(c, object)) o->flags |= GONE;
    int moves = o->movement != 0;
    for (uint32_t child = children; child && !moves;) {
        struct object *k = EDIT(struct object, child);
        if (k->movement) {
            SPEND(43);
            k->since = *VIEW(int16_t, CLOCK);
            moves = 1;
        }
        child = k->sibling;
        if (child && !moves) SPEND(13);
    }
    if (moves) swd_moves_now(c, object);
    o->flags &= ~(uint32_t)UNHURT;
    swd_take_radius(c, object);
    swd_send(c, object, 9, 1);
}
PORT(8c08e340) { swd_become(c, c->r[4], c->r[5], c->r[6] & 0xFFFFu, c->r[7]); }

/* 0x8C08E540: an object that has waited to do that for another */
PORT(8c08e540) {
    ENTER(0x8c08e540u);
    FRAME(8);
    uint32_t object = c->r[4];
    if (c->r[5] == TIME_IS_UP) {
        const struct object *o = VIEW(struct object, object);
        swd_become(c, o->others[0], o->kit, o->piece, o->child);
        swd_free(c, object);
    }
    c->r[0] = 0;
}

/* 0x8C08E580 */
void swd_burst_into(kr_ctx *c, uint32_t object, uint32_t kit, uint32_t piece) {
    ENTER(0x8c08e580u);
    FRAME(96);
    swd_send(c, object, 9, 0);
    uint32_t where = VIEW(struct kit, kit)->pieces + 28u + 36u * piece, children = 0;
    const struct piece *p = VIEW(struct piece, where);
    struct object *o = EDIT(struct object, object);
    uint32_t parts = p->child, there = IN_FRAME(0);
    swd_piece_in_world(c, EDIT(matrix, there), object, where);
    children = swd_scatter(c, kit, parts, there, o->number);
    if (p->number == (int16_t)AT_ONCE || !p->number) {
        swd_become(c, object, kit, piece, children);
        return;
    }
    uint32_t later = swd_make_empty(c, sizeof(struct object));
    struct object *l = EDIT(struct object, later);
    l->kit = kit;
    l->piece = (uint16_t)piece;
    l->method = WAITS_TO_BECOME;
    l->others[0] = object;
    l->child = children;
    o->flags |= UNHURT;
    o->piece = (uint16_t)piece;
    swd_set_timer(c, later, (uint16_t)p->number);
}
PORT(8c08e580) { swd_burst_into(c, c->r[4], c->r[5], c->r[6] & 0xFFFFu); }

/* 0x8C08E680 and 0x8C08E6A0 */
uint32_t swd_becomes(kr_ctx *c, uint32_t object) {
    ENTER(0x8c08e680u);
    FRAME(4);
    const struct object *o = VIEW(struct object, object);
    return swd_piece_for(c, o->kit, o->piece, BECOMES);
}
uint32_t swd_leave_wreck(kr_ctx *c, uint32_t object) {
    ENTER(0x8c08e6a0u);
    FRAME(8);
    uint32_t piece = swd_becomes(c, object);
    if (!piece) return 0;
    swd_burst_into(c, object, VIEW(struct object, object)->kit, piece & 0xFFFFu);
    return 1;
}
PORT(8c08e680) { c->r[0] = swd_becomes(c, c->r[4]); }
PORT(8c08e6a0) { c->r[0] = swd_leave_wreck(c, c->r[4]); }
