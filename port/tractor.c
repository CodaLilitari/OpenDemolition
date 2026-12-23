/* OpenDemolition's port: the Tractor Beam. It grows towards its target and holds it at that distance. Charged twice it
 * also sends a grip along, which hangs on to the target and carries it off; charged three times it pulls everything near
 * its target to that, and in the end grips all of it. Charged to the full it is a pulse around the vehicle, which draws in
 * all others and holds those that come too near.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "effects.h"
#include "match.h"
#include "shots.h"
#include "sound.h"
#include "terrain.h"
#include "weapons.h"

#include <math.h>

enum { SOUND_BEAM = 48, SOUND_GRIP = 49, SOUND_BANG = 55, SOUND_FAILS = 61 };
enum { BURST = 90, FAILS = 91 };                    /* effects */
enum { GRIP = 40 };                                 /* piece of the weapon's kit */
enum { BEAM_END = 38, SPARK = 79, RING = 125, CAUGHT = 126, PULSE = 127 };      /* pieces of the arena's */
#define BEAMS        0x8C0DE938u                    /* uint32_t[4]: another, by how far it is charged */
#define FLASH        0x8804020u
#define NEAR         5.625f

#define CARRIES      0x8C087720u                    /* methods */
#define IS_SPARK     0x8C087840u
#define IS_FIELD     0x8C087900u
#define IS_GRIP      0x8C087C40u
#define IS_BEAM      0x8C0881E0u
#define IS_PULSE     0x8C088920u
#define WAITS        0x8C088D00u

static void add(vector *to, const vector *v) {
    to->x += v->x;
    to->y += v->y;
    to->z += v->z;
}
static void multiply(vector *v, float by) {
    v->x *= by;
    v->y *= by;
    v->z *= by;
}
static void make_even(matrix *m, float size) { m->m[0] = m->m[5] = m->m[10] = size; }

/* ---- what a grip leaves behind ---------------------------------------------------------------------------------------------- */

/* 0x8C087720: goes on as the grip flew, and the vehicle it held comes along (`place` is its speed). */
static int32_t carry(kr_ctx *c, uint32_t object, uint32_t message) {
    ENTER(0x8c087720u);
    FRAME(96);
    const struct object *o = VIEW(struct object, object);
    if (message == TICK) {
        struct vehicle *v = EDIT(struct vehicle, o->others[0]);
        vector *at = swd_at(object), way;
        add(at, &o->place);
        way = (vector){at->x - v->is.at.m[12], 0.0f, at->z - v->is.at.m[14]};
        swd_direction_of(c, &way, &way);
        v->speed.x += way.x * 0.015625f - v->speed.x * 0.015625f;
        v->speed.z += way.z * 0.015625f - v->speed.z * 0.015625f;
        return 0;
    }
    if (message != TIME_IS_UP) return 0;
    swd_delete(c, object);
    return -1;
}
PORT(8c087720) { c->r[0] = (uint32_t)carry(c, c->r[4], c->r[5]); }

/* ---- the field around a target ------------------------------------------------------------------------------------------------ */

struct spark {
    struct object is;
    uint32_t unknown[4];
    vector flies;
};
_Static_assert(sizeof(struct spark) == 196, "a spark");

/* 0x8C087840: flies to the middle, a little faster every tick */
static int32_t spark(kr_ctx *c, uint32_t object, uint32_t message) {
    ENTER(0x8c087840u);
    FRAME(4);
    if (message == TICK) {
        vector *flies = &EDIT(struct spark, object)->flies;
        add(swd_at(object), flies);
        flies->x = flies->x * 0.015625f + flies->x;
        flies->y = flies->y * 0.015625f + flies->y;
        flies->z = flies->z * 0.015625f + flies->z;
        return 0;
    }
    if (message != REACHED) return 0;
    swd_delete_anywhere(c, object);
    return -1;
}
PORT(8c087840) { c->r[0] = (uint32_t)spark(c, c->r[4], c->r[5]); }

struct field { struct object is; uint32_t target, beam; };

/* Whether something is so near to a place that a beam gets hold of it. It is asked from a little above. */
static int is_near(const vector *place, const struct object *o, vector *way) {
    *way = (vector){place->x - o->at.m[12], place->y - o->at.m[13] - 0.3125f, place->z - o->at.m[14]};
    return !(fabsf(way->x) > NEAR) && !(fabsf(way->z) > NEAR) && !(fabsf(way->y) > NEAR);
}

static void throw_spark(kr_ctx *c, const matrix *there) {
    uint32_t object = swd_make(c, *VIEW(uint32_t, KITS), SPARK, sizeof(struct spark), WITH_MOVEMENT);
    struct spark *s = EDIT(struct spark, object);
    swd_copy_blocks(c, &s->is.at, there, 4);
    vector way;
    float dice = (float)swd_random(c);
    way.x = (dice + dice) * 0.000030517578125f - 1.0f;
    way.y = -((float)swd_random(c) * 0.000030517578125f);
    dice = (float)swd_random(c);
    way.z = (dice + dice) * 0.000030517578125f - 1.0f;
    swd_direction(c, &way, &way);
    s->is.at.m[12] += way.x * 3.75f;
    s->is.at.m[13] += way.y * 3.75f;
    s->is.at.m[14] += way.z * 3.75f;
    s->flies = (vector){-way.x * 0.04656665772199631f, -way.y * 0.04656665772199631f, -way.z * 0.04656665772199631f};
    s->is.method = IS_SPARK;
    s->is.flags = IS_TOLD | GONE | FACES_US | MOVES;
    swd_enter_lists(c, object);
}

/* 0x8C087900 */
static int32_t field(kr_ctx *c, uint32_t object, uint32_t message) {
    ENTER(0x8c087900u);
    FRAME(144);
    struct field *f = EDIT(struct field, object);
    if (message == TIME_IS_UP) {
        swd_send(c, f->beam, SPECIAL, 0);
        swd_take_off(c, object);
        swd_delete_with_shadow(c, object);
        return -1;
    }
    if (message == END) {
        swd_stop_sound(c, f->is.sound);
        f->is.sound = 0;
        return 0;
    }
    if (message != TICK) return 0;
    uint32_t weapon = swd_in_world(c, swd_parent(c, object));
    matrix there;
    swd_copy_blocks(c, &there, VIEW(matrix, swd_in_world(c, f->target)), 4);
    swd_place_back(c, VIEW(matrix, weapon), PLACE_IN(&VIEW(struct object, f->target)->at), swd_at(object));
    EACH_NODE(node, ALL, 110) {
        uint32_t other = THING_AT(node);
        struct vehicle *v = EDIT(struct vehicle, other);
        if (v->is.kind != A_VEHICLE || !v->is.strength || !(v->is.flags & CAN_BE_SEEN)) continue;
        if (other == f->target || v->is.number == f->is.number) continue;
        vector way;
        if (!is_near(PLACE_IN(&there), &v->is, &way)) continue;
        swd_direction(c, &way, &way);
        v->speed.x += way.x * 0.00390625f;
        v->speed.y += way.y * 0.00390625f;
        v->speed.z += way.z * 0.00390625f;
        if (v->is.number < 0) swd_rumble_once(c, ~v->is.number, 4);
    }
    if (swd_random(c) % 4 == 0) throw_spark(c, &there);
    return 0;
}
PORT(8c087900) { c->r[0] = (uint32_t)field(c, c->r[4], c->r[5]); }

/* ---- a grip ----------------------------------------------------------------------------------------------------------------------- */

struct grip {
    struct object is;                               /* `what`: GROWS and so on; angles.x is the beam, place.x its size */
    uint32_t owner;
    uint32_t target;
    vector flies;
    int16_t left;
};
_Static_assert(offsetof(struct grip, left) == 0xBC, "a grip");
enum { GROWS, FLIES, HOLDS, SHRINKS };
static uint32_t *beam_of(struct grip *g) { return (uint32_t *)(void *)&g->is.angles.x; }

static int32_t grip_ticks(kr_ctx *c, uint32_t object, struct grip *g) {
    vector *at = swd_at(object);
    switch (g->is.what) {
    case GROWS: {
        g->is.place.x += 0.03333333507180214f;
        if (2.0f > g->is.place.x) {
            make_even(&g->is.at, g->is.place.x);
            return 0;
        }
        *at = *VIEW(vector, swd_place_in_world(c, object));                     /* and leaves the weapon */
        swd_take_off(c, object);
        swd_add(c, ALL, object);
        const vector *to = &VIEW(struct object, g->target)->place;
        vector way = {to->x - at->x, to->y - at->y, to->z - at->z};
        if (30.0f > swd_direction(c, &way, &way)) {
            g->flies = (vector){way.x * 0.46566659212112427f, way.y * 0.46566659212112427f, way.z * 0.46566659212112427f};
            g->is.what = FLIES;
            g->is.flags &= ~(uint32_t)GONE;
            swd_set_timer(c, object, 180);
        } else {
            swd_set_timer(c, object, 0);
        }
        return 0;
    }
    case FLIES:
        add(at, &g->flies);
        if (swd_height_at(c, at->x, at->z) > at->y) {
            SPEND(43);
            return 0;
        }
        swd_play(c, *VIEW(uint32_t, SOUNDS), SOUND_BANG, 1, place_address(object));
        swd_effect(c, own_place_address(object), BURST);
        swd_destroy(c, object, 1);
        return -1;
    case HOLDS:
        if (--g->left) SPEND(84);
        else g->is.what = SHRINKS;
        return 0;
    case SHRINKS:
        g->is.place.x -= 0.03333333507180214f;
        if (0.20000000298023224f > g->is.place.x) {
            swd_delete_part(c, object);
            return -1;
        }
        make_even(&g->is.at, g->is.place.x);
        return 0;
    }
    SPEND(16);
    return 0;
}

static int32_t grip_touches(kr_ctx *c, uint32_t object, struct grip *g, uint32_t other) {
    struct object *o = EDIT(struct object, other);
    if (o->kind != A_VEHICLE) {
        SPEND(45);
        return 0;
    }
    if (g->target != other) {
        SPEND(50);
        return 0;
    }
    uint32_t beam = *beam_of(g), carrier = swd_make_empty(c, sizeof(struct object));
    struct object *h = EDIT(struct object, carrier);
    *swd_at(carrier) = *PLACE_IN(&g->is.at);
    h->place = (vector){g->flies.x * 0.5f, g->flies.y * 0.5f, g->flies.z * 0.5f};
    h->others[0] = other;
    h->method = CARRIES;
    swd_set_timer(c, carrier, 60);
    swd_is_told_now(c, carrier);
    swd_flash(c, place_address(carrier), FLASH);
    if (g->is.phase != 2 && VIEW(struct object, beam)->method == IS_BEAM) swd_set_timer(c, beam, 0);
    vector *at = swd_at(object), way = {at->x - o->at.m[12], at->y - o->at.m[13], at->z - o->at.m[14]};
    o->at.m[13] -= 0.3125f;
    swd_turn_back(c, &o->at, &way, at);
    swd_remove(c, ALL, object);
    g->is.what = HOLDS;
    g->is.flags |= GONE;
    g->left = 60;
    swd_set_timer(c, object, 180);
    swd_hang_last(c, other, object);
    return 0;
}

/* 0x8C087C40 */
static int32_t grip(kr_ctx *c, uint32_t object, uint32_t message, uint32_t argument) {
    ENTER(0x8c087c40u);
    FRAME(140);
    struct grip *g = EDIT(struct grip, object);
    if (message == TICK) return grip_ticks(c, object, g);
    if (message == TOUCHES) return grip_touches(c, object, g, VIEW(struct contact, argument)->other);
    if (message == TIME_IS_UP && g->is.what <= FLIES) return swd_shot_ends(c, object, NULL, FAILS, SOUND_FAILS);
    return 0;
}
PORT(8c087c40) { c->r[0] = (uint32_t)grip(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C0880C0: a new one, or 0 if the weapon hangs on nothing that drives */
static uint32_t make_grip(kr_ctx *c, uint32_t weapon, uint32_t beam) {
    ENTER(0x8c0880c0u);
    FRAME(12);
    uint32_t vehicle = swd_topmost(c, weapon);
    if (VIEW(struct object, vehicle)->kind != A_VEHICLE) return 0;
    uint32_t object = swd_make_shot(c, vehicle, beam, GRIP, sizeof(struct shot), 0);
    struct grip *g = EDIT(struct grip, object);
    uint32_t charge = VIEW(struct object, beam)->phase;
    g->is.flags = HAS_OWNER | FACES_US | GONE | FACES_US_AS_IT_IS;
    g->is.strength = strengths_of(TRACTOR)->takes[charge] / 4;
    g->is.full_strength = strengths_of(TRACTOR)->goes_in[charge];
    g->is.method = IS_GRIP;
    g->is.phase = (uint8_t)charge;
    *beam_of(g) = beam;
    swd_moves_now(c, object);
    swd_is_told_now(c, object);
    g->is.place.x = 0.4000000059604645f;
    swd_set_timer(c, object, 180);
    swd_play(c, *VIEW(uint32_t, SOUNDS), SOUND_GRIP, 0, place_address(object));
    for (uint32_t part = g->is.child; part;) {
        if (VIEW(struct object, part)->model) EDIT(struct object, part)->flags |= FACES_US;
        part = VIEW(struct object, part)->sibling;
        if (part) SPEND(11);
    }
    return object;
}
PORT(8c0880c0) { c->r[0] = make_grip(c, c->r[4], c->r[5]); }

static uint32_t send_grip(kr_ctx *c, uint32_t weapon, uint32_t beam, uint32_t target, float size) {
    uint32_t object = make_grip(c, weapon, beam);
    if (!object) return 0;
    struct grip *g = EDIT(struct grip, object);
    swd_no_turn(c, &g->is.at);
    make_even(&g->is.at, size);
    g->target = target;
    swd_hang_last(c, weapon, object);
    return object;
}

/* ---- the beam ----------------------------------------------------------------------------------------------------------------------- */

struct beam {
    struct object is;                               /* `what`: REACHES or PULLS */
    uint32_t target;
    uint32_t unknown_ac;
    float length;
    float hold;                                     /* how far away it keeps its target */
    uint32_t unknown_b8[7];
};
_Static_assert(sizeof(struct beam) == 212, "a beam");
enum { REACHES, PULLS };

/* A weapon that is in use looks as if from far away, and moves. */
static void rest_again(kr_ctx *c, uint32_t weapon) {
    if (!weapon) return;
    swd_moves_no_more(c, weapon);
    EDIT(struct object, weapon)->far_from = 0.0f;
}

/* It has got there: a grip follows, or the field. */
static void has_reached(kr_ctx *c, uint32_t object, struct beam *b, uint32_t weapon) {
    if (b->is.phase == 1) {
        if (!send_grip(c, weapon, object, b->target, 0.4000000059604645f)) SPEND(24);
    } else if (b->is.phase == 2) {
        uint32_t around = swd_make_empty(c, sizeof(struct field));
        struct field *f = EDIT(struct field, around);
        swd_hang_last(c, weapon, around);
        *swd_at(around) = *PLACE_IN(&VIEW(struct object, b->target)->at);
        f->is.method = IS_FIELD;
        f->target = b->target;
        f->beam = object;
        f->is.number = VIEW(struct object, swd_topmost(c, object))->number;
        swd_set_timer(c, around, 150);
        swd_set_timer(c, object, 210);
        swd_copy_blocks(c, &f->is.at, &VIEW(struct object, b->target)->at, 4);
        swd_is_told_now(c, around);
        f->is.sound = (uint8_t)swd_play(c, *VIEW(uint32_t, SOUNDS), SOUND_BEAM, 0, place_address(around));
        swd_set_pitch(c, f->is.sound, 1.587399959564209f);
    }
}

/* The target may not come nearer or go farther away than when the beam got there, and after that it comes nearer slowly. */
static void pull(kr_ctx *c, struct beam *b, const matrix *there, const vector *way, float length) {
    struct vehicle *v = EDIT(struct vehicle, b->target);
    vector pull;
    b->length = length;
    multiply(&v->speed, 0.75f);
    multiply(&v->spin, 0.5f);
    swd_turn(c, there, way, &pull);
    float by = b->hold - length;
    v->speed.x += by * pull.x * 0.125f;
    if (!(by > 0.0f)) v->speed.y += by * pull.y * 0.125f;
    v->speed.z += by * pull.z * 0.125f;
    if (b->hold > 2.0f) {
        float more = b->hold - 2.0f;
        b->hold -= 0.015625f > more ? more : 0.015625f;
    }
}

/* Whether it is over. The game looks for FROZEN among the flags of `state`, where nothing is ever frozen. */
static int is_over(kr_ctx *c, const struct beam *b, uint32_t weapon) {
    uint32_t vehicle = weapon ? swd_topmost(c, weapon) : 0;
    if (vehicle && VIEW(struct object, vehicle)->kind == A_VEHICLE && (uint32_t)(int32_t)VIEW(struct vehicle, vehicle)->state & FROZEN)
        return 1;
    if (!(8.0f > b->length)) return 1;
    if (!b->target) return 0;
    const struct vehicle *t = VIEW(struct vehicle, b->target);
    return !t->is.strength || ((uint32_t)(int32_t)t->state & FROZEN) != 0;
}

static int32_t beam_ticks(kr_ctx *c, uint32_t object, struct beam *b) {
    uint32_t weapon = swd_parent(c, object), there = swd_in_world(c, weapon);
    vector to = {0.0f, 0.0f, 16.0f}, way;
    if (b->target) swd_place_back(c, VIEW(matrix, there), PLACE_IN(&VIEW(struct object, b->target)->at), &to);
    float far = swd_direction(c, &to, &way) * 0.5f;
    if (b->is.what == REACHES) {
        if (far > b->length) {
            if (b->length > 7.199999809265137f) {
                SPEND(13);
            } else {
                float step = b->is.phase == 2 ? 0.30000001192092896f : 0.20000000298023224f, rest = far - b->length;
                b->length += step > rest ? rest : step;
            }
        } else if (b->target) {
            b->is.what++;
            b->hold = far;
            has_reached(c, object, b, weapon);
        } else {
            swd_set_timer(c, object, 0);
            return 0;
        }
    } else if (b->is.what == PULLS) {
        pull(c, b, VIEW(matrix, there), &way, far);
    }
    *EDIT(float, MODEL_RADIUS(b->is.model)) = b->length * *VIEW(float, SHAPE_RADIUS(b->is.model));
    if (b->is.phase <= 1 && is_over(c, b, weapon)) {
        rest_again(c, swd_parent(c, object));
        swd_delete_part(c, object);
        b->is.method = 0;
        return -1;
    }
    float *m = b->is.at.m;
    swd_face(c, &b->is.at, &way);
    m[12] = m[8] * 0.140625f;
    m[13] = m[9] * 0.140625f - 0.078125f;
    m[14] = m[10] * 0.140625f;
    m[8] *= b->length;
    m[9] *= b->length;
    m[10] *= b->length;
    swd_set_sound_place(c, b->is.sound, there + 48u);
    return 0;
}

/* The field is over: everything that is near the target gets a grip of its own. */
static void grip_all(kr_ctx *c, uint32_t object, const struct beam *b) {
    uint32_t weapon = swd_parent(c, object), vehicle = swd_topmost(c, object);
    matrix there;
    swd_copy_blocks(c, &there, VIEW(matrix, swd_in_world(c, b->target)), 4);
    if (!NEXT(VIEW(struct list, ALL)->first)) SPEND(61);
    EACH_NODE(node, ALL, 101) {
        uint32_t other = THING_AT(node);
        const struct object *o = VIEW(struct object, other);
        if (o->kind != A_VEHICLE || !o->strength || other == vehicle || !(o->flags & CAN_BE_SEEN)) continue;
        vector way;
        if (is_near(PLACE_IN(&there), o, &way)) send_grip(c, weapon, object, other, 0.20000000298023224f);
    }
}

/* 0x8C0881E0 */
static int32_t beam(kr_ctx *c, uint32_t object, uint32_t message) {
    ENTER(0x8c0881e0u);
    FRAME(180);
    struct beam *b = EDIT(struct beam, object);
    switch (message) {
    case TICK:
        return beam_ticks(c, object, b);
    case SPECIAL:
        grip_all(c, object, b);
        return 0;
    case TIME_IS_UP: {
        uint32_t weapon = swd_parent(c, object);
        if (b->target) swd_take(c, b->target, (uint16_t)b->is.strength, (uint16_t)b->is.full_strength, VIEW(vector, NOWHERE));
        rest_again(c, weapon);
        swd_delete_part(c, object);
        return -1;
    }
    case END:
        swd_stop_sound(c, b->is.sound);
        b->is.sound = 0;
        b->is.method = 0;
        return 0;
    }
    return 0;
}
PORT(8c0881e0) { c->r[0] = (uint32_t)beam(c, c->r[4], c->r[5]); }

/* ---- the pulse ---------------------------------------------------------------------------------------------------------------------------- */

struct pulse {
    struct object is;                               /* `phase`: ticks until it looks around again */
    uint32_t unknown_a8;
    uint32_t count, held[6];                        /* vehicles */
    uint32_t rings[2];
};
_Static_assert(sizeof(struct pulse) == 208 && offsetof(struct pulse, rings) == 0xC8, "a pulse");

static void hold(kr_ctx *c, uint32_t object, struct pulse *p, uint32_t vehicle, uint32_t other) {
    uint32_t light = swd_make(c, *VIEW(uint32_t, KITS), CAUGHT, sizeof(struct object), WITH_MOVEMENT);
    swd_flash(c, place_address(vehicle), FLASH);
    struct object *l = EDIT(struct object, light);
    l->place = (vector){0.0f, 0.0f, 0.0f};
    swd_no_turn(c, &l->at);
    swd_hang_last(c, object, light);
    l->method = A_LIGHT;
    p->held[p->count++] = other;
    multiply(&EDIT(struct vehicle, other)->speed, 0.5f);
    swd_hit_by(c, other, vehicle, (uint16_t)p->is.strength, (uint16_t)p->is.full_strength, 1, VIEW(vector, NOWHERE));
    swd_play(c, *VIEW(uint32_t, SOUNDS), SOUND_GRIP, 0, place_address(vehicle));
}

static void pulse_ticks(kr_ctx *c, uint32_t object, struct pulse *p, uint32_t weapon) {
    if (p->is.phase--) return;
    uint32_t there = swd_in_world(c, object), vehicle = swd_topmost(c, weapon);
    const struct object *own = VIEW(struct object, vehicle);
    if (own->kind != A_VEHICLE) return;
    p->is.phase = 2;
    swd_set_sound_place(c, p->is.sound, there + 48u);
    EACH_NODE(node, ALL, 301) {
        uint32_t other = THING_AT(node);
        struct vehicle *v = EDIT(struct vehicle, other);
        if (v->is.kind != A_VEHICLE || other == vehicle) continue;
        uint32_t i = 0;
        while (i < p->count && p->held[i] != other)
            if (++i < p->count) SPEND(10);
        if (i < p->count) continue;
        vector way = {v->is.at.m[12] - own->at.m[12], 0.0f, v->is.at.m[14] - own->at.m[14]};
        if (!(24.0f > fabsf(way.x)) || !(24.0f > fabsf(way.z))) continue;
        multiply(&v->speed, 0.75f);
        multiply(&v->spin, 0.5f);
        float far = swd_direction(c, &way, &way), by = -2.0f;
        if (own->radius + v->is.radius + 0.9375f > far) {
            hold(c, object, p, vehicle, other);
        } else {
            float near = 1.0f - far * 0.0416666679084301f;
            by = (near > 0.0f ? near : 0.0f) * 0.0625f + 0.25f;
        }
        v->speed.x -= by * way.x;
        v->speed.y -= by * way.y;
        v->speed.z -= by * way.z;
    }
}

/* 0x8C088920 */
static int32_t pulse(kr_ctx *c, uint32_t object, uint32_t message) {
    ENTER(0x8c088920u);
    FRAME(84);
    uint32_t weapon = swd_parent(c, object);
    struct pulse *p = EDIT(struct pulse, object);
    switch (message) {
    case TICK:
        pulse_ticks(c, object, p, weapon);
        return 0;
    case TIME_IS_UP:                                /* first of the half second before it begins, then of all of it */
        if (++p->is.what == 1) {
            swd_is_told_now(c, object);
            swd_set_timer(c, object, 90);
            return -1;
        }
        if (weapon) swd_moves_no_more(c, weapon);
        swd_delete_part(c, object);
        return -1;
    case END:
        swd_stop_sound(c, p->is.sound);
        return 0;
    }
    return 0;
}
PORT(8c088920) { c->r[0] = (uint32_t)pulse(c, c->r[4], c->r[5]); }

/* 0x8C088D00: the second ring begins later */
PORT(8c088d00) {
    ENTER(0x8c088d00u);
    FRAME(8);
    uint32_t object = c->r[4];
    if (c->r[5] == TIME_IS_UP) {
        swd_begin_movement(c, object, 0);
        swd_moves_now(c, object);
        EDIT(struct object, object)->method = 0;
    }
    c->r[0] = 0;
}

/* ---- the weapon --------------------------------------------------------------------------------------------------------------------------- */

static void fire_beam(kr_ctx *c, uint32_t weapon, uint32_t vehicle, uint32_t charge) {
    uint32_t kit = *VIEW(uint32_t, KITS);
    uint32_t object = swd_make(c, kit, *VIEW(uint16_t, BEAMS + 4u * charge), sizeof(struct beam), WITH_MOVEMENT);
    uint32_t end = swd_make(c, kit, BEAM_END, sizeof(struct object), WITH_MOVEMENT);
    swd_no_turn(c, &EDIT(struct object, end)->at);
    EDIT(struct object, end)->flags |= FACES_US | GONE | FACES_US_AS_IT_IS;
    swd_hang_last(c, object, end);
    struct beam *b = EDIT(struct beam, object);
    b->is.method = IS_BEAM;
    b->is.phase = (uint8_t)charge;
    b->is.strength = strengths_of(TRACTOR)->takes[charge];
    b->is.full_strength = strengths_of(TRACTOR)->goes_in[charge];
    b->is.far_model = b->is.model;
    b->target = VIEW(struct vehicle, vehicle)->target;
    EDIT(struct object, weapon)->far_from = 1.0f;
    swd_hang_last(c, weapon, object);
    swd_is_told_now(c, object);
    swd_set_timer(c, object, 300);
    b->is.sound = (uint8_t)swd_play(c, *VIEW(uint32_t, SOUNDS), SOUND_BEAM, 0, place_address(object));
}

static void reach_far(uint32_t object) {
    uint32_t model = VIEW(struct object, object)->model;
    if (model) *EDIT(float, MODEL_RADIUS(model)) = 24.0f;
}
static void fire_pulse(kr_ctx *c, uint32_t weapon) {
    uint32_t kit = *VIEW(uint32_t, KITS), ring[2];
    uint32_t object = swd_make(c, kit, PULSE, sizeof(struct pulse), WITH_MOVEMENT);
    for (int i = 0; i < 2; i++) ring[i] = swd_make(c, kit, RING, sizeof(struct object), WITH_MOVEMENT);
    struct pulse *p = EDIT(struct pulse, object);
    p->is.method = IS_PULSE;
    p->is.phase = 3;
    p->is.strength = strengths_of(TRACTOR)->takes[3];
    p->is.full_strength = strengths_of(TRACTOR)->goes_in[3];
    p->is.radius = 16.0f;
    struct object *second = EDIT(struct object, ring[1]);
    second->method = WAITS;
    second->flags &= ~(uint32_t)MOVES;
    swd_set_timer(c, ring[1], 15);
    swd_hang_last(c, weapon, object);
    swd_no_turn(c, &p->is.at);
    for (int i = 0; i < 2; i++) swd_no_turn(c, &EDIT(struct object, ring[i])->at);
    for (int i = 0; i < 2; i++) EDIT(struct object, ring[i])->place = (vector){0.0f, 0.0f, 0.0f};
    for (int i = 0; i < 2; i++) swd_hang_last(c, object, ring[i]);
    swd_set_timer(c, object, 30);
    swd_moves_no_more(c, ring[1]);
    for (int i = 0; i < 2; i++) p->rings[i] = ring[i];
    *EDIT(vector, IN_FRAME(12)) = *VIEW(vector, swd_place_in_world(c, weapon));
    p->is.sound = (uint8_t)swd_play(c, *VIEW(uint32_t, SOUNDS), SOUND_BEAM, 0, IN_FRAME(12));
    for (int i = 0; i < 2; i++) reach_far(ring[i]);
    if (p->is.child) reach_far(p->is.child);
}

/* What the computer asks: how far it shall charge it. Only for a target that is slow and near. */
static int32_t would_hit(kr_ctx *c, uint32_t vehicle) {
    const struct vehicle *v = VIEW(struct vehicle, vehicle), *target = VIEW(struct vehicle, v->target);
    const int16_t *costs = strengths_of(TRACTOR)->costs;
    float fast = target->fast;
    if (fast > 0.04656665772199631f || !(v->is.flags & CAN_BE_SEEN)) return 0;
    if (swd_distance(c, PLACE_IN(&v->is.at), &target->is.place) > 8.0f) return 0;
    if (v->energy > costs[3] * 8 && 0.011641664430499077f > fast) return 4;
    if (v->energy > costs[2] * 8 && 0.023283328860998154f > fast) return 3;
    if (v->energy > costs[1] * 8 && 0.03492499515414238f > fast) return 2;
    return 1;
}

/* 0x8C088D40 */
static int32_t weapon(kr_ctx *c, uint32_t object, uint32_t message, uint32_t argument) {
    ENTER(0x8c088d40u);
    FRAME(64);
    if (message == WOULD_HIT) return would_hit(c, argument);
    if (message != FIRE || VIEW(struct object, object)->child) return 0;
    uint32_t charge = swd_charge(argument);
    if (charge == 3) fire_pulse(c, object);
    else fire_beam(c, object, argument, charge);
    if (!(VIEW(struct object, object)->flags & MOVES)) swd_moves_now(c, object);
    return strengths_of(TRACTOR)->rest;
}
PORT(8c088d40) { c->r[0] = (uint32_t)weapon(c, c->r[4], c->r[5], c->r[6]); }
