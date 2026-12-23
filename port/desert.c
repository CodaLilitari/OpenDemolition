/* OpenDemolition's port: the Desert: a Bantha on its round, a Sarlacc, which swallows vehicles and spits them out again, a Sandcrawler
 * that opens its ramp if it is shot at, buildings with a way below the ground between them, and machines that let off steam.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "arenas.h"
#include "camera.h"
#include "effects.h"
#include "match.h"
#include "sound.h"
#include "terrain.h"
#include "things.h"

#include <math.h>
#include <stddef.h>
#include <stdlib.h>

#define LIES_THERE 0x8C0E93F0u                      /* int8_t[3]: which of the dropped weapons do (arenas.h) */

/* 0x8C0A5F20: the arena itself */
PORT(8c0a5f20) {
    ENTER(0x8c0a5f20u);
    FRAME(8);
    uint32_t arena = c->r[4], message = c->r[5];
    if (message == BEGIN) memset(kr_port_edit(LIES_THERE, DROPPED_KINDS), 0, DROPPED_KINDS);
    if (message == TAKEN) swd_weapon_is_taken(arena, c->r[6], LIES_THERE);
    else swd_usual_arena(c, arena, message);
    c->r[0] = 0;
}

/* 0x8C0A6000: puts one of them down */
static uint32_t drop_weapon(kr_ctx *c, const vector *place) {
    ENTER(0x8c0a6000u);
    FRAME(12);
    if (swd_all_lie_there(LIES_THERE)) return 0;
    uint32_t which = swd_next_to_drop(c, (uint32_t)(swd_random(c) * DROPPED_KINDS / 32768), LIES_THERE, 8);
    *EDIT(int8_t, LIES_THERE + which) = 1;
    return swd_put_weapon(c, which + FIRST_DROPPED, place);
}
PORT(8c0a6000) { c->r[0] = drop_weapon(c, VIEW(vector, c->r[4])); }

/* ---- the Bantha ------------------------------------------------------------------------------------------------------------------------------ */

enum { FIRST_BANTHA = 97, A_GATE_AHEAD = 49 };      /* numbers. At a crossing it waits while the Sandcrawler is near. */
static void walk(kr_ctx *c, uint32_t bantha, struct animal *b) {
    const vector *at = swd_at(bantha);
    if (--b->next <= 0) {
        b->next = (int16_t)(swd_random(c) * 300 / 32768 + 60);
        swd_play(c, SOUNDS_OF(bantha), 0, 0, place_address(bantha));
    }
    int waits = 0;
    if (b->is.what == ROAMS) {
        const struct curve_end *to = VIEW(struct curve_end, VIEW(struct curve, b->goes.curve)->to);
        uint32_t other = to->flags & 16 && !b->goes.so_far ? swd_numbered_anywhere(c, A_GATE_AHEAD) : 0;
        if (other) {
            const vector *its = swd_at(other);
            waits = 211.25f > (its->x - at->x) * (its->x - at->x) + (its->z - at->z) * (its->z - at->z);
        }
    }
    if (waits) {
        b->speed = 0.0f;
        b->time += 0.25f;
    } else if (b->is.what == ROAMS || b->is.what == FLEES) {
        swd_animal_hurries(b);
    } else if (b->is.what == CALMS_DOWN || b->is.what == RECOVERS) {
        swd_animal_slows(b);
    }
    swd_animal_goes(c, bantha, b, NULL, 65);
}
/* It butts who is before it, and pushes away who is beside or behind it. */
static void butt(kr_ctx *c, uint32_t bantha, struct animal *b, const struct contact *t) {
    struct vehicle *v = EDIT(struct vehicle, t->other);
    const vector *at = swd_at(bantha);
    const float *ahead = &b->is.at.m[8];
    vector to = {v->is.at.m[12] - at->x, -0.3125f, v->is.at.m[14] - at->z};
    if (!(to.x * ahead[0] + to.z * ahead[2] > 0.0f)) {
        swd_direction(c, &to, &to);
        to = (vector){to.x * 0.0625f, to.y * 0.0625f, to.z * 0.0625f};
        swd_push_in_world(c, t->other, &to, PLACE_IN(&v->is.at));
        return;
    }
    matrix m;
    swd_copy_blocks(c, &m, VIEW(matrix, swd_in_world(c, bantha)), 4);
    vector push = {m.m[8] * 0.25f, m.m[9] * 0.25f - 0.052083336f, m.m[10] * 0.25f};
    uint32_t touch = IN_FRAME(60);
    swd_find_touch_of_other(c, bantha, t, touch);
    vector place = VIEW(struct touch, touch)->place;
    place = (vector){place.x * 0.5f, place.y * 0.5f, place.z * 0.5f};
    swd_place(c, &v->is.at, &place, &place);
    swd_push_in_world(c, t->other, &push, &place);
    if (v->is.number < 0) swd_rumble_once(c, ~v->is.number, 20);
    swd_hit_somewhere(c, t->other, v->is.number < 0 ? -75 : -20, 0);
    v->is.at.m[13] -= 0.15625f;
    swd_begin_movement_at(c, bantha, 1, (uint32_t)whole(b->time));
    swd_play(c, SOUNDS_OF(bantha), 1, 0, place_address(bantha));
    b->speed = 2.47f;
    b->is.what = CHARGES;
    swd_flash(c, place_address(t->other), 0x20404040u);
}
/* 0x8C0A60A0 */
static int32_t bantha(kr_ctx *c, uint32_t bantha, uint32_t message, uint32_t argument) {
    ENTER(0x8c0a60a0u);
    FRAME(328);
    struct animal *b = message == HOW_LARGE ? NULL : EDIT(struct animal, bantha);
    switch (message) {
    case TICK:
        walk(c, bantha, b);
        break;
    case BEGIN:
        b->is.flags = (b->is.flags | IS_TOLD) & ~(uint32_t)MOVES;
        swd_begin_animal(c, bantha, b->is.number - FIRST_BANTHA, 22);
        break;
    case TIME_IS_UP:
        if (b->is.what == FLEES) {
            b->is.what = CALMS_DOWN;
            b->faster = -0.033333335f;
        } else {
            SPEND(18);
        }
        break;
    case TOUCHES: {
        const struct contact *t = VIEW(struct contact, argument);
        uint8_t kind = VIEW(struct object, t->other)->kind;
        if (b->is.what == ROAMS && kind == A_VEHICLE) {
            butt(c, bantha, b, t);
        } else if (kind != A_SHOT && kind != 49) {  /* Nothing has that kind. */
            SPEND(16);
        } else if (b->is.what != ROAMS) {
            SPEND(22);
        } else {
            b->is.what = FLEES;
            b->faster = 0.33333334f;
            swd_play(c, SOUNDS_OF(bantha), 1, 0, place_address(bantha));
            swd_set_timer(c, bantha, 120);
        }
        break;
    }
    case REACHED:
        if (b->is.what == CHARGES) {
            swd_begin_movement_at(c, bantha, 0, (uint32_t)whole(b->time));
            b->is.what = RECOVERS;
            b->faster = -0.025000002f;
            return -2;
        }
        SPEND(10);
        break;
    case HOW_LARGE:
        return sizeof(struct animal);
    }
    return 0;
}
PORT(8c0a60a0) { c->r[0] = (uint32_t)bantha(c, c->r[4], c->r[5], c->r[6]); }

/* ---- the Sarlacc ------------------------------------------------------------------------------------------------------------------------------- */

/* 0x8C0A68A0: a place in its mouth, for one vehicle: others[0]. It hangs on the monster until that spits the vehicle out. */
enum { SPITS_OUT = 18 };                            /* a message from the monster */
static int32_t swallowed(kr_ctx *c, uint32_t mouth, uint32_t message, uint32_t argument) {
    ENTER(0x8c0a68a0u);
    FRAME(80);
    struct object *m = EDIT(struct object, mouth);
    if (message > SPITS_OUT) return 0;
    uint32_t vehicle = m->others[0];
    struct vehicle *v = vehicle ? EDIT(struct vehicle, vehicle) : NULL;
    if (message == TICK) {
        vector *at = swd_at(vehicle);
        if (!m->what) {
            const vector *middle = swd_at(mouth);
            vector to = {middle->x - at->x, middle->y - at->y, middle->z - at->z};
            v->speed.x -= v->speed.x * 0.0625f;
            v->speed.y -= v->speed.y * 0.0625f;
            v->speed.z -= v->speed.z * 0.0625f;
            swd_direction(c, &to, &to);
            v->speed.x = to.x * 0.0078125f + v->speed.x;
            v->speed.y = to.y * 0.0078125f + v->speed.y;
            v->speed.z = to.z * 0.0078125f + v->speed.z;
            if (!v->is.strength) {
                swd_send(c, mouth, SPITS_OUT, 0);
                return 0;
            }
        }
        at->x += v->speed.x;
        at->y += v->speed.y;
        at->z += v->speed.z;
        if (v->is.strength) swd_live(c, vehicle, argument);
        else SPEND(42);
    } else if (message == HURT) {
        if (v->is.number < 0) swd_rumble(c, ~v->is.number, 32, 255, 32, 64);
        swd_hit_somewhere(c, vehicle, (int32_t)argument, 1);
    } else if (message == SPITS_OUT) {
        v->is.angles.x = 7281.0f;
        v->is.angles.y = (float)swd_random(c);
        v->is.angles.z = 0.0f;
        swd_turn_in_place(c, vehicle);
        v->spin = (vector){0.0f, 0.0f, 0.0f};
        const float *ahead = &v->is.at.m[8], by = v->is.strength ? 0.18626663f : 0.093133315f;
        v->speed = (vector){ahead[0] * by, ahead[1] * by, ahead[2] * by};
        m->what = 1;
        if (v->camera) EDIT(struct object, v->camera)->flags &= ~(uint32_t)FLIES_BY;
        swd_take_off(c, mouth);
        swd_set_timer(c, mouth, v->is.number < 0 ? 75 : 90);
    } else if (message == TIME_IS_UP) {
        uint32_t flags = v->is.flags;
        v->is.flags = flags & ~(uint32_t)(FROZEN | GONE);
        if (!(flags & IS_TOLD)) swd_is_told_now(c, vehicle);
        swd_delete(c, mouth);
        return -1;
    }
    return 0;
}
PORT(8c0a68a0) { c->r[0] = (uint32_t)swallowed(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C0A6BE0: the monster. `what`: 0 while it waits, 1 when somebody is near, 2 if it has got somebody, 3 to 8 while it chews.
 * others[0]: which part says when a movement has ended */
enum { WAITS, REACHES_OUT, HAS_SOMEBODY, CHEWS, HAS_CHEWED = 8, CLOSES_ITS_MOUTH };
static void tell_mouth(kr_ctx *c, uint32_t monster, uint32_t message, uint32_t argument) {
    for (uint32_t part = VIEW(struct object, monster)->child; part;) {
        uint32_t next = message == SPITS_OUT ? VIEW(struct object, part)->sibling : 0;  /* It goes away for that. */
        swd_send(c, part, message, argument);
        if (message != SPITS_OUT) next = VIEW(struct object, part)->sibling;
        part = next;
        if (part) SPEND(10);
    }
}
static int32_t monster_goes_on(kr_ctx *c, uint32_t monster, struct object *m, uint32_t part) {
    switch (m->what) {
    case HAS_SOMEBODY:
        m->what = CHEWS;
        swd_begin_movement(c, monster, 3);
        m->sound = (uint8_t)swd_play(c, SOUNDS_OF(monster), 2, 0, own_place_address(monster));
        return -2;
    case CHEWS:
        m->others[0] = part;
        /* fall through */
    case CHEWS + 1:
    case CHEWS + 2:
    case CHEWS + 3:
    case CHEWS + 4:
        if (m->others[0] != part) {
            SPEND(80);
            return 0;
        }
        tell_mouth(c, monster, HURT, (uint32_t)-50);
        swd_flash(c, place_address(monster), 0x08808080u);
        m->what++;
        return 0;
    case HAS_CHEWED:
        if (m->others[0] != part) {
            SPEND(8);
            return 0;
        }
        swd_play(c, SOUNDS_OF(monster), 4, 0, own_place_address(monster));
        swd_begin_movement(c, monster, 4);
        tell_mouth(c, monster, SPITS_OUT, monster);
        swd_stop_sound(c, m->sound);
        m->sound = 0;
        m->phase = 0;
        m->what++;
        return -2;
    case CLOSES_ITS_MOUTH:
        if (m->others[0] != part) {
            SPEND(56);
            return 0;
        }
        /* fall through */
    case REACHES_OUT:
        m->what = WAITS;
        swd_go_over_to(c, monster, 0, 16);
        return -2;
    }
    SPEND(19);
    return 0;
}
static void monster_touches(kr_ctx *c, uint32_t monster, struct object *m, const struct contact *t) {
    uint32_t vehicle = t->other;
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    if (v->is.kind != A_VEHICLE) {
        SPEND(74);
        return;
    }
    if (!v->is.strength) {
        SPEND(79);
        return;
    }
    if (v->is.flags & FROZEN || t->other_part != vehicle) return;
    const vector *at = swd_at(monster), *its = swd_at(vehicle);
    vector to = {at->x - its->x, at->y - its->y, at->z - its->z}, there;
    swd_direction(c, &to, &there);
    v->speed.x = there.x * 0.0052083335f + v->speed.x;
    v->speed.y = there.y * 0.0052083335f + v->speed.y;
    v->speed.z = there.z * 0.0052083335f + v->speed.z;
    if (m->what == WAITS || m->what == CLOSES_ITS_MOUTH) {
        m->what = REACHES_OUT;
        swd_go_over_to(c, monster, 2, 16);
        swd_play(c, SOUNDS_OF(monster), 3, 0, own_place_address(monster));
    }
    if (v->is.number < 0) swd_rumble_softly(c, ~v->is.number, 64, 4, 255);
    if (!(4.0f > fabsf(to.x)) || !(4.0f > fabsf(to.z))) return;
    uint32_t mouth = swd_make_with_method(c, 0x8C0A68A0u, 0, NONE, 0);
    struct object *o = EDIT(struct object, mouth);
    swd_piece_in_world(c, &o->at, monster, swd_mark_on(c, monster, 0x8000u));
    o->flags |= UNSEEN;
    o->others[0] = vehicle;
    swd_hang_first(c, monster, mouth);
    swd_is_told_now(c, mouth);
    swd_is_not_told(c, vehicle);
    v->is.flags |= FROZEN;
    if (v->is.number < 0) swd_rumble_softly(c, ~v->is.number, 128, 255, 0);
    if (v->camera) {                                /* It looks on from an example. */
        struct camera *camera = EDIT(struct camera, v->camera);
        camera->is.flags |= FLIES_BY;
        camera->is.place = VIEW(struct object, swd_numbered(c, EXAMPLES, 515, 0))->place;
        camera->flies = (vector){0.0f, 0.0f, 0.0f};
    }
    if (m->what == REACHES_OUT) m->what = HAS_SOMEBODY;
}
PORT(8c0a6be0) {
    ENTER(0x8c0a6be0u);
    FRAME(64);
    uint32_t monster = c->r[4], message = c->r[5], argument = c->r[6];
    struct object *m = EDIT(struct object, monster);
    int32_t result = 0;
    if (message == TOUCHES) {
        monster_touches(c, monster, m, VIEW(struct contact, argument));
    } else if (message == REACHED) {
        result = monster_goes_on(c, monster, m, argument);
    } else if (message == BEGIN) {
        m->kind = A_WEAPON;
        m->phase = 0;
        swd_piece_place(c, &m->place, monster, swd_mark_on(c, monster, 0x8000u));
    } else {
        SPEND(12);
    }
    c->r[0] = (uint32_t)result;
}

/* ---- the Sandcrawler ------------------------------------------------------------------------------------------------------------------------------ */

struct crawler {
    struct object is;                               /* `what`: below; `phase`: 0 if it never stops */
    uint32_t wheels[4];                             /* objects: where it touches the ground, */
    uint32_t ramp;                                  /* what it can open, */
    uint32_t weapon;                                /* and what lies in it then, or 0 */
    int16_t unknown;
    int8_t visits;                                  /* How many can still have been in it: after that it does not stop any more. */
    uint8_t unknown_c3;
    uint32_t honked;                                /* when, in frames */
    uint32_t curve;
    float rest, speed, faster, time;                /* as an animal's */
    int32_t left, so_far;
    struct stepper x, z;
    uint32_t unknown_too[8];
};
_Static_assert(sizeof(struct crawler) == 292 && offsetof(struct crawler, curve) == 0xC8 && offsetof(struct crawler, x) == 0xE4, "the crawler");
enum { DRIVES, SLOWS, OPENS, IS_OPEN, CLOSES, SPEEDS_UP };
enum { THE_RAMP = 4 };                              /* its number */

/* 0x8C0A6FE0: who drives up the ramp. A struct passage (arenas.h), but others[1] is the crawler. */
enum { GOES_IN, IS_INSIDE, COMES_OUT, IS_OUT };
static int32_t up_the_ramp(kr_ctx *c, uint32_t passage, uint32_t message) {
    ENTER(0x8c0a6fe0u);
    FRAME(160);
    struct object *o = EDIT(struct object, passage);
    uint32_t vehicle = o->others[0];
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    vector *at = swd_at(vehicle);
    if (message == TICK) {
        if (o->what == GOES_IN) {
            const vector *to = swd_at(passage);
            swd_turn_towards(c, &v->is, &o->at);
            float x = fabsf(at->x - to->x), y = fabsf(at->y - to->y), z = fabsf(at->z - to->z), away = x > z ? x : z;
            if (0.3125f > (away > y ? away : y)) {
                *at = *to;
                swd_set_timer(c, passage, 0);
            }
        } else if (o->what == IS_INSIDE) {          /* It turns to the way out. */
            matrix turn;
            v->speed = (vector){0.0f, 0.0f, 0.0f};
            swd_no_turn(c, &turn);
            turn.m[0] = turn.m[10] = kr_turn_sine(273u + 0x4000u);
            turn.m[8] = kr_turn_sine(273u);
            turn.m[2] = -turn.m[8];
            swd_turn_world(c, &turn, &v->is.at);
        }
        at->x += v->speed.x;
        at->y += v->speed.y;
        at->z += v->speed.z;
        return 0;
    }
    if (message != TIME_IS_UP) return 0;
    switch (o->what++) {
    case GOES_IN: {
        struct crawler *k = EDIT(struct crawler, o->others[1]);
        if (k->weapon) {
            swd_send(c, k->weapon, TAKEN, vehicle);
            k->weapon = 0;
        }
        swd_straighten(c, &v->is.at);
        swd_set_timer(c, passage, 120);
        return 0;
    }
    case IS_INSIDE: {
        const float *ahead = &v->is.at.m[8];
        v->speed = (vector){ahead[0] * 0.16298331f, ahead[1] * 0.16298331f, ahead[2] * 0.16298331f};
        swd_set_volume(c, swd_play(c, *VIEW(uint32_t, SOUNDS), 26, 0, place_address(vehicle)), 1.5f);
        swd_set_timer(c, passage, 5);
        return 0;
    }
    case COMES_OUT:
        v->is.what = 0;
        v->is.flags &= ~(uint32_t)(FROZEN | ON_ITS_WAY);
        v->throttle = 0;
        swd_angles_of(c, &v->is.at, &v->is.angles);
        if (v->is.strength) swd_is_told_now(c, vehicle);
        swd_set_timer(c, passage, 60);
        return 0;
    case IS_OUT:
        if (v->camera) EDIT(struct object, v->camera)->flags &= ~(uint32_t)FLIES_BY;
        v->is.flags &= ~(uint32_t)GONE;
        swd_delete(c, passage);
        return -1;
    }
    SPEND(15);
    return 0;
}
PORT(8c0a6fe0) { c->r[0] = (uint32_t)up_the_ramp(c, c->r[4], c->r[5]); }

static void take_in(kr_ctx *c, uint32_t crawler, uint32_t vehicle) {
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    uint32_t passage = swd_make_empty(c, sizeof(struct object));
    struct object *p = EDIT(struct object, passage);
    EDIT(struct object, swd_holder(c, crawler))->flags |= TOUCHES_SOMETHING;
    p->others[1] = crawler;
    swd_take_in(c, passage, vehicle, 0x8C0A6FE0u);
    uint32_t piece = swd_mark_on(c, crawler, THE_WAY_IN);
    if (piece) {
        matrix m;
        vector to;
        swd_sound_of_passage(c, vehicle);
        swd_piece_in_world(c, &m, crawler, piece);
        *swd_at(passage) = *PLACE_IN(&m);
        swd_direction_to(c, &to, PLACE_IN(&v->is.at), PLACE_IN(&m));
        v->speed = (vector){to.x * 0.11641665f, to.y * 0.11641665f, to.z * 0.11641665f};
        to = (vector){m.m[8], m.m[9], m.m[10]};
        swd_stands_along(c, &p->at, &to);
        v->spin = (vector){0.0f, 0.0f, 0.0f};
        if (v->camera) {
            struct camera *camera = EDIT(struct camera, v->camera);
            camera->is.flags |= FLIES_BY | IS_BEHIND;
            camera->flies = (vector){0.0f, 0.0f, 0.0f};
        }
    }
    swd_set_timer(c, crawler, 240);
    swd_passes(c, passage);
}

/* The way it is going, and what it does on that */
static void goes(kr_ctx *c, uint32_t crawler, struct crawler *k, vector *ahead) {
    k->time += k->speed;
    swd_move_on(c, crawler, k->time);
    float steps = k->rest + k->speed;
    int32_t count = whole(steps);
    k->rest = steps - (float)count;
    for (; count > 0; count--) {
        if (--k->left > 0) {
            swd_step(c, 2, &k->x);
        } else {
            if (!k->so_far) k->curve = swd_next_curve(c, k->curve);
            swd_next_stretch(c, k->curve, &k->x, &k->so_far, &k->left);
        }
        if (count > 1) SPEND(52);
    }
    vector up, *at = swd_at(crawler);
    *ahead = (vector){k->x.by, 0.0f, k->z.by};
    at->x = k->x.at;
    at->z = k->z.at;
    swd_smooth_slope_at(c, &up, at->x, at->z);
    swd_direction(c, ahead, ahead);
    swd_unit_of(c, &up, &up);
    swd_stand_facing(c, &k->is.at, ahead, &up);
}
/* It leans as three of its wheels stand on the ground. */
static void lean(kr_ctx *c, uint32_t crawler, struct crawler *k, const vector *ahead) {
    float heights[4];
    vector place, normal;
    for (int i = 0; i < 4; i++) {
        if (i) SPEND(20);
        swd_place(c, &k->is.at, &VIEW(struct object, k->wheels[i])->place, &place);
        heights[i] = swd_height_under(c, crawler, &place, &normal, NULL);
    }
    const vector *one = &VIEW(struct object, k->wheels[0])->place, *beside = &VIEW(struct object, k->wheels[1])->place;
    const vector *behind = &VIEW(struct object, k->wheels[2])->place;
    vector x = {beside->x - one->x, heights[1] - heights[0], 0.0f}, y, z;
    swd_direction(c, &x, &x);
    float higher = heights[0] - heights[2];
    z = (vector){x.y * higher / x.x, higher, one->z - behind->z};
    swd_direction(c, &z, &z);
    swd_cross(c, &y, &z, &x);
    matrix leans = {{x.x, x.y, x.z, 0.0f, y.x, y.y, y.z, 0.0f, z.x, z.y, z.z}};
    matrix faces = {{ahead->z, 0.0f, -ahead->x, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, ahead->x, 0.0f, ahead->z}};
    swd_turn_both(c, &faces, &leans, &k->is.at);
    swd_turn(c, &k->is.at, one, &place);
    swd_at(crawler)->y = heights[0] - place.y;
}
static void crawl(kr_ctx *c, uint32_t crawler, struct crawler *k, uint32_t ticks) {
    uint32_t place = place_address(crawler);
    switch (k->is.what) {
    case SLOWS:
        k->speed += k->faster;
        if (k->speed > 0.0f) break;
        k->speed = 0.0f;
        k->is.what = OPENS;
        swd_play(c, SOUNDS_OF(crawler), 9, 0, place);
        swd_play_on(c, k->is.sound, SOUNDS_OF(crawler), 7, 0, place);
        k->ramp = swd_part_by(c, crawler, THE_RAMP, 8);
        ticks = 1;
        uint32_t piece = swd_mark_on(c, crawler, THE_WAY_IN);
        if (piece) {
            vector inside;
            swd_piece_place(c, &inside, crawler, piece);
            k->weapon = drop_weapon(c, &inside);
            if (k->weapon) swd_set_timer(c, k->weapon, 1200);
        }
        k->is.flags &= ~(uint32_t)TOUCHES_SOMETHING;
        /* fall through */
    case OPENS: {
        struct object *ramp = EDIT(struct object, k->ramp);
        ramp->angles.x -= 97.0f;
        if (-11650.0f > ramp->angles.x) {
            k->is.what = IS_OPEN;
            swd_play_on(c, k->is.sound, SOUNDS_OF(crawler), 9, 0, place);
            k->is.sound = 0;
            ramp->flags &= ~(uint32_t)GONE;
            swd_set_timer(c, crawler, 600);
        }
        swd_turn_in_place(c, k->ramp);
        break;
    }
    case CLOSES: {
        struct object *ramp = EDIT(struct object, k->ramp);
        ramp->angles.x += 97.0f;
        if (ramp->angles.x > 0.0f) {
            k->is.what = SPEEDS_UP;
            k->rest = 0.0f;
            k->faster = 0.008333334f;
            swd_play_on(c, k->is.sound, SOUNDS_OF(crawler), 6, FOLLOWS, place);
        }
        swd_turn_in_place(c, k->ramp);
        if (k->weapon) {
            swd_set_timer(c, k->weapon, 1);
            k->weapon = 0;
        }
        break;
    }
    case SPEEDS_UP:
        k->speed += k->faster;
        if (1.0f > k->speed) break;
        if (k->is.flags & TOUCHES_SOMETHING) k->visits--;
        k->is.what = DRIVES;
        break;
    }
    if (k->speed == 0.0f) return;
    vector ahead;
    goes(c, crawler, k, &ahead);
    if (ticks) lean(c, crawler, k, &ahead);
}
static void hurt_crawler(kr_ctx *c, uint32_t crawler, struct crawler *k, int32_t by) {
    swd_hurt(c, crawler, (uint32_t)(by > 100 ? 100 : by));
    if (k->is.what != DRIVES) {
        k->is.strength = k->is.full_strength;
    } else if (!k->visits) {
        SPEND(35);
    } else if ((uint16_t)k->is.strength > (uint16_t)k->is.full_strength * 3 >> 2) {
        SPEND(48);
    } else if (!k->is.phase) {
        SPEND(51);
    } else {
        k->faster = -0.016666668f;
        k->is.what = SLOWS;
        k->is.strength = k->is.full_strength;
    }
}
/* 0x8C079E20: something that goes at `speed` runs into a vehicle, which bounces off and is hurt. Returns how hard, or 0. Where goes
 * to `place`. */
static float runs_into(kr_ctx *c, uint32_t object, const struct contact *t, vector *place, float speed) {
    ENTER(0x8c079e20u);
    FRAME(140);
    const struct object *o = VIEW(struct object, object);
    if (o->flags & FROZEN) return 0.0f;
    swd_find_touch_of_other(c, object, t, IN_FRAME(0));
    struct touch touch = *VIEW(struct touch, IN_FRAME(0));
    vector faces;
    swd_turn_back(c, &o->at, &touch.normal, &faces);
    if (!(faces.z > 0.5f)) return 0.0f;             /* only with its front */
    struct vehicle *v = EDIT(struct vehicle, t->other);
    vector by = {v->speed.x - o->at.m[8] * speed, v->speed.y, v->speed.z - o->at.m[10] * speed}, *n = &touch.normal;
    if (place) *place = touch.place;
    float hard = by.z * n->z + (by.x * n->x + by.y * n->y);
    hard += hard;
    if (!(0.0f > hard)) return 0.0f;
    float push = -(touch.away * 0.0078125f + hard);
    vector pushes = {touch.normal_there.x * push, touch.normal_there.y * push, touch.normal_there.z * push};
    swd_push(c, t->other, &pushes, &touch.place);
    swd_hit(c, t->other, whole((v->is.number >= 0 ? 64.0f : 128.0f) * hard), &touch.place, 1);
    return hard;
}
PORT(8c079e20) {
    kr_setf(c, 0, runs_into(c, c->r[4], VIEW(struct contact, c->r[5]), c->r[6] ? EDIT(vector, c->r[6]) : NULL, kr_f(c, 4)));
}
static void crawler_touches(kr_ctx *c, uint32_t crawler, struct crawler *k, const struct contact *t) {
    const struct object *other = VIEW(struct object, t->other);
    if (swd_is_zone(t->bounds)) {
        if (other->kind != A_VEHICLE) SPEND(40);
        else if (other->flags & FROZEN) SPEND(46);
        else if (!other->strength) SPEND(50);
        else take_in(c, crawler, t->other);
    } else if (other->kind == A_VEHICLE && !(other->flags & FROZEN)) {
        vector place;
        if (k->speed == 0.0f) {
            SPEND(28);
            return;
        }
        if (runs_into(c, crawler, t, &place, 0.093133315f) == 0.0f) {
            SPEND(35);
            return;
        }
        uint32_t frames = *VIEW(uint32_t, FRAMES);
        if (k->honked && !(abs((int32_t)(frames - k->honked)) > swd_random(c) * 15 / 32768 + 15)) {
            SPEND(63);
            return;
        }
        k->honked = *VIEW(uint32_t, FRAMES);
        swd_play(c, *VIEW(uint32_t, SOUNDS), 2, 0, place_address(t->other));
    } else if (other->kind != A_SHOT) {
        SPEND(8);
    } else {
        hurt_crawler(c, crawler, k, (uint16_t)other->strength);
    }
}
static void begin_crawler(kr_ctx *c, uint32_t crawler, struct crawler *k) {
    k->is.sound = (uint8_t)swd_play(c, SOUNDS_OF(crawler), 6, FOLLOWS, place_address(crawler));
    k->curve = swd_curve_at(c, &k->is.place, -1);
    k->is.flags = (k->is.flags | BOUNDS_HANG_ON | NOT_WITH_TREE | IS_TOLD) & ~(uint32_t)MOVES;
    swd_begin_movement(c, crawler, 0);
    for (int32_t i = 0; i < 4; i++) {
        if (i) SPEND(8);
        k->wheels[i] = swd_part(c, crawler, i);
    }
    k->speed = 1.0f;
    k->so_far = 0;
    swd_next_stretch(c, k->curve, &k->x, &k->so_far, &k->left);
    *swd_at(crawler) = VIEW(struct curve_end, VIEW(struct curve, k->curve)->from)->place;
    k->is.place = *swd_at(crawler);
    EDIT(struct object, swd_part_by(c, crawler, THE_RAMP, 8))->flags |= GONE;
    k->visits = 3;
}
/* 0x8C0A7300 */
static int32_t crawler(kr_ctx *c, uint32_t crawler, uint32_t message, uint32_t argument) {
    ENTER(0x8c0a7300u);
    FRAME(468);
    struct crawler *k = message == HOW_LARGE ? NULL : EDIT(struct crawler, crawler);
    switch (message) {
    case TICK:
        crawl(c, crawler, k, argument);
        break;
    case BEGIN:
        begin_crawler(c, crawler, k);
        break;
    case TIME_IS_UP:
        if (k->is.what != IS_OPEN) {
            SPEND(12);
            break;
        }
        k->is.what = CLOSES;
        EDIT(struct object, k->ramp)->flags |= GONE;
        swd_play(c, SOUNDS_OF(crawler), 9, 0, place_address(crawler));
        k->is.sound = (uint8_t)swd_play(c, SOUNDS_OF(crawler), 7, 0, place_address(crawler));
        break;
    case TOUCHES:
        crawler_touches(c, crawler, k, VIEW(struct contact, argument));
        break;
    case HOW_LARGE:
        return sizeof(struct crawler);
    case HURT:
        hurt_crawler(c, crawler, k, (int32_t)argument);
        break;
    case WRECKED:
        if (argument) {
            SPEND(21);
        } else {
            swd_is_not_told(c, crawler);
            swd_stop_sound(c, k->is.sound);
        }
        break;
    }
    return 0;
}
PORT(8c0a7300) { c->r[0] = (uint32_t)crawler(c, c->r[4], c->r[5], c->r[6]); }

/* ---- buildings ------------------------------------------------------------------------------------------------------------------------------------- */

/* 0x8C0A7EA0: stations: number 81 gives energy, 82 shield, and 83 is only one of the three ways out. */
enum { GIVES_ENERGY = 81, GIVES_SHIELD, GIVES_NOTHING, EXITS = 3 };
static int32_t building(kr_ctx *c, uint32_t station, uint32_t message, uint32_t argument) {
    ENTER(0x8c0a7ea0u);
    FRAME(24);
    static const struct station_costs costs = {.same = 35, .burst = 20, .used = 21, .other = 27};
    int16_t number = message == HOW_LARGE ? 0 : VIEW(struct object, station)->number;
    if (message == BEGIN) {
        if (number <= GIVES_SHIELD && swd_begin_station(c, station, number == GIVES_ENERGY)) {
            swd_hide_signs(c, station, number == GIVES_ENERGY ? 2 : 1, 0, 17);
            swd_look_full(c, station);
            return 0;
        }
        if (number != GIVES_NOTHING) swd_close_station(c, station, number == GIVES_ENERGY);
        for (uint32_t part = VIEW(struct object, station)->child; part;) {      /* no sign at all */
            struct object *p = EDIT(struct object, part);
            if (p->number == 1 || p->number == 2) p->flags |= UNSEEN | GONE;
            else if (p->number) p->kind = A_WEAPON;
            part = p->sibling;
            if (part) SPEND(21);
        }
        return 0;
    }
    if (number == GIVES_NOTHING && message == TOUCHES) {
        const struct object *other = VIEW(struct object, VIEW(struct contact, argument)->other);
        if (other->kind == A_SHOT) swd_hurt(c, station, (uint16_t)other->strength);
        else SPEND(27);
        return 0;
    }
    if (number == GIVES_NOTHING && message == WRECKED && !argument) {
        swd_end_station(c, station);
        SPEND(39);
        return 0;
    }
    return swd_usual_station(c, station, message, argument, number == GIVES_ENERGY, 1, costs);
}
PORT(8c0a7ea0) { c->r[0] = (uint32_t)building(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C0A8360: the way down. One comes up in one of the buildings. */
static const struct passes BELOW = {
    .method = 0x8c0a8100u, .flight = 120, .unseen = 120, .speed = 0.08149166f, .volume = 1.5f, .comes_out = 12, .then = 48,
    .looks_back = 1, .stops_turning = 1
};
PORT(8c0a8100) { c->r[0] = (uint32_t)swd_pass(c, &BELOW, c->r[4], c->r[5]); }
static void goes_down(kr_ctx *c, uint32_t entry, uint32_t vehicle) {
    uint32_t passage = swd_make_empty(c, sizeof(struct object)), holder = swd_holder(c, entry);
    swd_take_in(c, passage, vehicle, BELOW.method);
    int32_t number = swd_random(c) * EXITS / 32768 + GIVES_ENERGY;
    uint32_t exit = swd_numbered_in_tree(c, number);
    uint32_t piece = exit ? swd_piece_numbered(c, VIEW(struct object, exit)->kit, 6, THE_WAY_OUT) : 0;
    if (piece) {
        swd_sound_of_passage(c, vehicle);
        swd_comes_out_at(c, vehicle, exit, piece);
        EDIT(struct object, vehicle)->place.y -= 0.625f;
        vector in = swd_way_in(c, entry, holder);
        swd_goes_into(c, passage, &in, number + 431);
    }
    swd_passes(c, passage);
}
PORT(8c0a8360) {
    ENTER(0x8c0a8360u);
    FRAME(228);
    uint32_t entry = c->r[4], message = c->r[5], argument = c->r[6];
    if (message == TOUCHES) {
        const struct contact *t = VIEW(struct contact, argument);
        const struct object *other = VIEW(struct object, t->other);
        if (swd_is_zone(t->bounds)) {
            if (other->kind != A_VEHICLE) SPEND(30);
            else if (other->flags & FROZEN) SPEND(36);
            else goes_down(c, entry, t->other);
        } else if (other->kind == A_SHOT) {
            swd_hurt(c, t->part, (uint16_t)other->strength);
        }
    } else if (message == HURT) {
        swd_hurt(c, entry, argument);
    } else if (message == BEGIN) {
        for (uint32_t part = VIEW(struct object, entry)->child; part;) {
            struct object *p = EDIT(struct object, part);
            if (p->number) p->kind = A_WEAPON;
            part = p->sibling;
            if (part) SPEND(11);
        }
    }
    c->r[0] = 0;
}

/* ---- what lets off steam --------------------------------------------------------------------------------------------------------------------------- */

/* 0x8C0A8780: the steam */
PORT(8c0a8780) {
    ENTER(0x8c0a8780u);
    FRAME(4);
    c->r[0] = (uint32_t)swd_flies_on(c, c->r[4], c->r[5], REACHED);
}

/* 0x8C0A8820: the machine. After three shots it begins to turn and blows steam upwards; if somebody comes near then, to both sides. */
enum { IS_STILL, IS_SHOT_AT, BEGINS, RUNS, BLOWS, IS_A_WRECK = 10 };
#define TURNS(head) EDIT(float, (head) + 0x9Cu)     /* how fast, in 4,096ths of a turn */
static int head_turns(kr_ctx *c, uint32_t head) {   /* whether there is steam in this tick */
    struct object *h = EDIT(struct object, head);
    swd_turn_a_little(c, &h->at, 0.0f, (float)whole(*TURNS(head)) * 0.00024414062f, 0.0f);
    if (h->phase-- == 0) {
        h->phase = 8;
        swd_straighten(c, &h->at);
    }
    return h->what-- == 0;
}
static uint32_t new_steam(kr_ctx *c) {
    uint32_t steam = swd_make(c, THE_KIT, 120, sizeof(struct object), WITH_MOVEMENT);
    struct object *s = EDIT(struct object, steam);
    s->flags = FACES_US_AS_IT_IS | IS_TOLD | GONE | FACES_US | MOVES;
    s->kind = A_WEAPON;
    s->angles.z = (float)swd_random(c);
    s->method = 0x8C0A8780u;
    return steam;
}
static void blow(kr_ctx *c, uint32_t steam, float from, float speed) {
    struct object *s = EDIT(struct object, steam);
    swd_enter_lists(c, steam);
    const float *ahead = &s->at.m[8];
    vector *at = swd_at(steam);
    *at = (vector){ahead[0] * from + at->x, ahead[1] * from + at->y, ahead[2] * from + at->z};
    s->place = (vector){ahead[0] * speed, ahead[1] * speed, ahead[2] * speed};
    swd_turn_in_place(c, steam);
}
static void machine_runs(kr_ctx *c, uint32_t machine, struct object *g) {
    uint32_t head = g->others[1];
    struct object *h = EDIT(struct object, head);
    if (g->what == BEGINS) {
        float turns = *TURNS(head) + 2.8444445f;
        *TURNS(head) = 512.0f > turns ? turns : 512.0f;
    }
    if (!head_turns(c, head)) {
        SPEND(58);
        return;
    }
    uint32_t steam = new_steam(c);
    h->what = 20;
    swd_copy_blocks(c, &EDIT(struct object, steam)->at, VIEW(matrix, swd_in_world(c, head)), 4);
    blow(c, steam, 0.5f, 0.050000004f);
    swd_play(c, SOUNDS_OF(machine), 5, 0, place_address(machine));
    if (g->what != RUNS) return;
    const vector *at = swd_at(machine);
    EACH_NODE(node, ALL, 33) {
        const struct object *v = VIEW(struct object, THING_AT(node));
        if (v->kind != A_VEHICLE || !v->strength || !(6.25f > fabsf(v->place.x - at->x)) || !(6.25f > fabsf(v->place.z - at->z))) continue;
        swd_set_timer(c, machine, 105);
        g->what = BLOWS;
        h->flags &= ~(uint32_t)GONE;
        g->radius = 4.25f;
        swd_play(c, *VIEW(uint32_t, SOUNDS), 59, 0, place_address(machine));
        return;
    }
}
static void machine_blows(kr_ctx *c, struct object *g) {
    uint32_t head = g->others[1];
    struct object *h = EDIT(struct object, head);
    if (!head_turns(c, head)) {
        SPEND(77);
        return;
    }
    matrix m;
    swd_copy_blocks(c, &m, VIEW(matrix, swd_in_world(c, head)), 4);
    h->what = 2;
    uint32_t steam = new_steam(c);
    swd_copy_blocks(c, &EDIT(struct object, steam)->at, &m, 4);
    float side = h->flags & TOUCHES_SOMETHING ? -1.0f : 1.0f;
    blow(c, steam, 0.5f * side, 0.15f * side);
    h->flags ^= TOUCHES_SOMETHING;                  /* and to the other side the next time */
}
static void machine_touches(kr_ctx *c, uint32_t machine, struct object *g, const struct contact *t) {
    struct vehicle *v = EDIT(struct vehicle, t->other);
    if (g->what == IS_A_WRECK) {
        SPEND(55);
        return;
    }
    if (swd_is_zone(t->bounds) && v->is.kind == A_VEHICLE) {
        matrix m;
        swd_copy_blocks(c, &m, VIEW(matrix, swd_in_world(c, machine)), 4);
        vector push = {m.m[8] * 0.0625f, m.m[9] * 0.0625f - 0.025f, m.m[10] * 0.0625f};
        uint32_t touch = IN_FRAME(0);
        swd_find_touch_of_other(c, machine, t, touch);
        vector place = VIEW(struct touch, touch)->place;
        place = (vector){place.x * 0.5f, place.y * 0.5f, place.z * 0.5f};
        swd_place(c, &v->is.at, &place, &place);
        if (!(v->is.flags & CAN_BE_SEEN)) push = (vector){push.x * 0.25f, push.y * 0.25f, push.z * 0.25f};
        swd_push_in_world(c, t->other, &push, &place);
        if (v->is.number < 0) swd_rumble_once(c, ~v->is.number, 20);
        v->is.at.m[13] -= 0.15625f;
        return;
    }
    if (v->is.kind != A_SHOT) {
        SPEND(10);
        return;
    }
    if (g->what == IS_STILL) {
        g->what = IS_SHOT_AT;
        swd_set_timer(c, machine, 60);
    } else if (g->what == IS_SHOT_AT) {
        g->what = BEGINS;
        swd_set_timer(c, machine, 180);
        swd_is_told_now(c, machine);
    }
    swd_hurt(c, machine, (uint16_t)v->is.strength);
}
PORT(8c0a8820) {
    ENTER(0x8c0a8820u);
    FRAME(224);
    uint32_t machine = c->r[4], argument = c->r[6];
    struct object *g = EDIT(struct object, machine);
    switch (c->r[5]) {
    case TICK:
        if (g->what == BEGINS || g->what == RUNS) machine_runs(c, machine, g);
        else if (g->what == BLOWS) machine_blows(c, g);
        break;
    case BEGIN: {
        uint32_t head = swd_part_by(c, machine, 1, 8);
        if (head) EDIT(struct object, head)->flags |= GONE;
        g->others[1] = head;
        break;
    }
    case TIME_IS_UP:
        if (g->what == BEGINS) {
            g->what = RUNS;
        } else if (g->what == BLOWS) {
            swd_is_not_told(c, machine);
            g->radius = 1.5f;
            EDIT(struct object, g->others[1])->flags |= GONE;
            g->what = IS_STILL;
        } else if (g->what == IS_SHOT_AT) {
            g->what = IS_STILL;
        }
        break;
    case TOUCHES:
        machine_touches(c, machine, g, VIEW(struct contact, argument));
        break;
    case HURT:
        swd_hurt(c, machine, argument);
        break;
    case WRECKED:
        if (g->what == IS_A_WRECK) break;
        swd_is_not_told(c, machine);
        g->what = IS_A_WRECK;
        break;
    }
    c->r[0] = 0;
}

/* ---- and more ------------------------------------------------------------------------------------------------------------------------------------- */

/* 0x8C0A8F80: a sail barge, which goes round along route 36, stern first as the route's curves are */
struct barge {
    struct object is;
    struct journey goes;
    uint32_t unknown[8];
};
_Static_assert(sizeof(struct barge) == 244, "a barge");
static uint32_t barge(kr_ctx *c, uint32_t barge, uint32_t message) {
    ENTER(0x8c0a8f80u);
    FRAME(100);
    if (message == HOW_LARGE) return sizeof(struct barge);
    struct barge *b = EDIT(struct barge, barge);
    vector *at = swd_at(barge);
    if (message == TICK) {
        static const vector up = {0.0f, -1.0f, 0.0f};
        swd_travel(c, &b->goes);
        vector ahead = {-b->goes.x.by, 0.0f, -b->goes.z.by};
        at->x = b->goes.x.at;
        at->z = b->goes.z.at;
        swd_direction(c, &ahead, &ahead);
        swd_stand_facing(c, &b->is.at, &ahead, &up);
    } else if (message == BEGIN) {
        b->is.flags = (b->is.flags | IS_TOLD) & ~(uint32_t)MOVES;
        swd_begin_movement(c, barge, 0);
        b->goes.curve = swd_curve_of(c, 36);
        b->goes.curve = swd_curve_near(c, b->goes.curve, &b->is.place, 20);
        b->goes.so_far = 0;
        swd_next_stretch(c, b->goes.curve, &b->goes.x, &b->goes.so_far, &b->goes.left);
        const vector *from = &VIEW(struct curve_end, VIEW(struct curve, b->goes.curve)->from)->place;
        at->x = from->x;
        at->z = from->z;
        b->is.place = *at;
        b->is.sound = (uint8_t)swd_play(c, SOUNDS_OF(barge), 8, FOLLOWS, place_address(barge));
    }
    return 0;
}
PORT(8c0a8f80) { c->r[0] = barge(c, c->r[4], c->r[5]); }

/* 0x8C0A91E0: the spine of a krayt dragon, which bars the way as a wall does */
PORT(8c0a91e0) {
    ENTER(0x8c0a91e0u);
    FRAME(4);
    if (c->r[5] == HURT) SPEND(18);
    c->r[0] = (uint32_t)swd_usual_wall(c, c->r[4], c->r[5], c->r[6]);
}
