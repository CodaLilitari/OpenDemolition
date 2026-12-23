/* OpenDemolition's port: the Rancor. Its special is its hand: whom it gets hold of with it is lifted, bitten and thrown away.
 * If it gets nobody, it strikes the ground so that everybody near is hurt and cannot drive for a while.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "effects.h"
#include "match.h"
#include "modules.h"
#include "sound.h"

#include <math.h>

#define IS_ARM   0x8C0B3FE0u                        /* methods */
#define IS_HAND  0x8C0B4020u
#define HAND_BOX 0x8C0DEEE0u                        /* struct bounds */
#define THE_HAND 0x801Fu                            /* mark on it */
enum { STRIKES = 5, DIES = 6 };                     /* more movements, */
enum { IS_DYING = 4, LIES, SINKS };                 /* and what it does besides the usual (modules.h) */
enum { SOUND_HAND = 3, SOUND_BITES = 4 };           /* of its own */
enum { A_CLOUD = 1 };                               /* piece */
enum { SOUND_STRIKES = 62 };                        /* of all */
#define STRIKE_LIGHT 0x4808080u

static uint32_t sounds_of(const struct object *o) { return VIEW(struct kit, o->kit)->sounds; }
#define ROARS(vehicle) (*(int32_t *)(void *)&LEGS(vehicle)->part)       /* It has no head to turn: how loud its breath is. */

/* ---- the hand ------------------------------------------------------------------------------------------------------------------------- */

/* The hand is an object with a box. Whoever is in it hangs, as others[1], where the hand's child is: that goes to the
 * hand's middle. Its `what` counts how often its time has been up. */
enum { NOTES_BOUNDS, LOOKS, BITES, THROWS, HAS_MISSED = 8, ENDS };

static void rumble_softly(kr_ctx *c, uint32_t vehicle, uint32_t a, uint32_t b, uint32_t d) {
    int32_t number = VIEW(struct object, vehicle)->number;
    if (number < 0) swd_rumble_softly(c, ~number, a, b, d);
}

static void begin_hand(kr_ctx *c, uint32_t hand, uint32_t vehicle) {
    struct object *h = EDIT(struct object, hand), *arm = EDIT(struct object, swd_parent(c, hand));
    h->bounds = HAND_BOX;
    h->others[0] = vehicle;
    arm->method = IS_ARM;
    arm->others[0] = hand;
    swd_set_timer(c, hand, 44);
    swd_play(c, sounds_of(h), SOUND_HAND, 0, place_address(vehicle));
}

/* The arm is itself again, and the vehicle stands. */
static void end_hand(kr_ctx *c, uint32_t hand) {
    uint32_t vehicle = VIEW(struct object, hand)->others[0];
    EDIT(struct object, vehicle)->flags &= ~(uint32_t)BOUNDS_HANG_ON;
    EDIT(struct object, swd_parent(c, hand))->method = 0;
    swd_delete_part(c, hand);
}

static void pull(kr_ctx *c, uint32_t hand) {
    const struct object *h = VIEW(struct object, hand);
    matrix *at = &EDIT(struct object, h->child)->at;
    swd_turn_a_little(c, at, -at->m[9] * 0.125f, (at->m[8] - at->m[2]) * 0.125f, at->m[1] * 0.125f);
    swd_straighten(c, at);
    for (int i = 12; i < 15; i++) at->m[i] -= at->m[i] * 0.125f;
    uint32_t in_world = swd_in_world(c, h->child);
    swd_copy_blocks(c, &EDIT(struct object, h->others[1])->at, VIEW(matrix, in_world), 4);
}

static int32_t get_hold_of(kr_ctx *c, uint32_t hand, uint32_t other) {
    struct object *h = EDIT(struct object, hand);
    struct vehicle *o = EDIT(struct vehicle, other);
    if (o->is.kind != A_VEHICLE) {
        SPEND(75);
        return 0;
    }
    if (o->is.flags & FROZEN) return 0;
    uint32_t held = swd_make_empty(c, sizeof(struct object)), in_world = swd_in_world(c, hand);
    swd_seen_from(c, VIEW(matrix, in_world), &o->is.at, &EDIT(struct object, held)->at);
    swd_hang_first(c, hand, held);
    h->others[1] = other;
    h->flags |= GONE;
    o->is.flags = (o->is.flags | FROZEN | ON_ITS_WAY | GONE) & ~(uint32_t)UNSEEN;
    EDIT(struct object, h->others[0])->flags &= ~(uint32_t)BOUNDS_HANG_ON;
    swd_is_not_told(c, other);
    swd_is_told_now(c, hand);
    o->speed = o->spin = (vector){0.0f, 0.0f, 0.0f};
    rumble_softly(c, other, 255, 3, 128);
    return 1;
}

static void bite(kr_ctx *c, uint32_t hand) {
    const struct object *h = VIEW(struct object, hand);
    uint32_t held = h->others[1], vehicle = h->others[0];
    swd_hit_by(c, held, vehicle, (uint16_t)VIEW(struct vehicle, vehicle)->special_strength, 50, 3, VIEW(vector, NOWHERE));
    swd_set_timer(c, hand, 70);
    swd_play(c, sounds_of(h), SOUND_BITES, 0, place_address(held));
    int32_t number = VIEW(struct object, held)->number;
    if (number < 0) swd_rumble(c, ~number, 4, 255, 8, 32);
    else SPEND(49);
}

static void throw(kr_ctx *c, uint32_t hand) {
    const struct object *h = VIEW(struct object, hand), *v = VIEW(struct object, h->others[0]);
    struct vehicle *held = EDIT(struct vehicle, h->others[1]);
    held->is.flags &= ~(uint32_t)(FROZEN | ON_ITS_WAY | GONE);
    held->speed = (vector){v->at.m[8], v->at.m[9], v->at.m[10]};
    swd_is_told_now(c, h->others[1]);
    swd_is_not_told(c, hand);
}

/* Everybody in a box of 20 cells is hurt, the more the nearer. */
static void strike(kr_ctx *c, uint32_t hand) {
    uint32_t here = swd_in_world(c, hand), at = here + 48u, vehicle = VIEW(struct object, hand)->others[0];
    swd_shake(c, at, 0);
    swd_flash(c, at, STRIKE_LIGHT);
    swd_play(c, *VIEW(uint32_t, SOUNDS), SOUND_STRIKES, 0, at);
    uint32_t cloud = swd_make(c, VIEW(struct object, hand)->kit, A_CLOUD, sizeof(struct object), WITH_MOVEMENT);
    struct object *k = EDIT(struct object, cloud);
    const vector *middle = VIEW(vector, at);
    k->flags |= MOVES;
    k->method = A_SPLASH;
    swd_stand_on_ground(c, &k->at, middle->x, middle->z);
    swd_enter_second(c, cloud);
    EACH_NODE(node, ALL, 99) {
        uint32_t other = THING_AT(node);
        const struct object *o = VIEW(struct object, other);
        if (other == vehicle || o->kind != A_VEHICLE || o->flags & HAS_BURST) continue;
        const float *its = &o->at.m[12];
        float x = fabsf(its[0] - middle->x), y = fabsf(its[1] - middle->y), z = fabsf(its[2] - middle->z);
        if (!(10.0f > x) || !(10.0f > y) || !(10.0f > z)) continue;
        swd_stall(c, other);
        float much = (float)(uint16_t)VIEW(struct vehicle, vehicle)->special_strength * 1.25f, far = y > z ? y : z;
        if (x > far) far = x;
        swd_hit_by(c, other, vehicle, whole(much / (far + 1.25f)), 50, 3, VIEW(vector, NOWHERE));
        rumble_softly(c, other, 255, 8, 8);
    }
    rumble_softly(c, vehicle, 255, 8, 8);
    swd_set_timer(c, hand, 26);
}

static void go_on(kr_ctx *c, uint32_t hand) {
    struct object *h = EDIT(struct object, hand);
    uint32_t vehicle = h->others[0];
    switch (h->what++) {
    case NOTES_BOUNDS:                              /* so that it can touch somebody from now on */
        swd_note_bounds(c, vehicle);
        swd_set_timer(c, hand, 26);
        return;
    case LOOKS:
        if (!h->others[1]) {
            EDIT(struct object, vehicle)->flags &= ~(uint32_t)BOUNDS_HANG_ON;
            h->what = HAS_MISSED;
        }
        swd_set_timer(c, hand, 38);
        return;
    case BITES:
        bite(c, hand);
        return;
    case THROWS:
        throw(c, hand);
        return;
    case HAS_MISSED:
        strike(c, hand);
        return;
    case ENDS:
        swd_change_steps(c, vehicle, STANDING, 16, STANDS);
        end_hand(c, hand);
        return;
    }
    if (h->what - 1 > ENDS) SPEND(48);
}

/* 0x8C0B4020: `argument` is the vehicle, when it begins. When the vehicle's movement has ended, it does. */
static int32_t hand(kr_ctx *c, uint32_t object, uint32_t message, uint32_t argument) {
    ENTER(0x8c0b4020u);
    FRAME(112);
    switch (message) {
    case BEGIN:
        begin_hand(c, object, argument);
        return 0;
    case TICK:
        pull(c, object);
        return 0;
    case TIME_IS_UP:
        go_on(c, object);
        return 0;
    case TOUCHES:
        return get_hold_of(c, object, VIEW(struct contact, argument)->other);
    case REACHED: {
        uint32_t vehicle = VIEW(struct object, object)->others[0];
        swd_begin_movement_at(c, vehicle, STANDING, (uint32_t)whole(LEGS(vehicle)->time));
        LEGS(vehicle)->what = STANDS;
        end_hand(c, object);
        return -1;
    }
    case FIRE:
        return 60;
    }
    return 0;
}
PORT(8c0b4020) { c->r[0] = (uint32_t)hand(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C0B3FE0: What the arm is told is for the hand. */
PORT(8c0b3fe0) {
    ENTER(0x8c0b3fe0u);
    FRAME(4);
    c->r[0] = (uint32_t)swd_send(c, VIEW(struct object, c->r[4])->others[0], c->r[5], c->r[6]);
}

/* ---- the vehicle ----------------------------------------------------------------------------------------------------------------------- */

static const struct way_to_walk ON_ITS_LEGS = {
    .levels = 0.015625f, .starts = 0.0052083334885537624f, .walks = 0.04854687675833702f, .slows = 0.042770832777023315f,
    .turning = 61.79594421386719f, .walking = 11.69020938873291f, .over_foot = 0.3125f, .engine = 1.0f / 49152.0f, .one_foot = 1
};

/* 0x8C0B4640: how it goes, and how it falls when it is dead */
static void drive(kr_ctx *c, uint32_t vehicle) {
    ENTER(0x8c0b4640u);
    FRAME(180);
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    struct legs *l = LEGS(vehicle);
    float *at = &v->is.at.m[12];
    at[0] += v->speed.x;
    at[1] += v->speed.y;
    at[2] += v->speed.z;
    if (l->what < IS_DYING) {
        swd_walk(c, vehicle, &ON_ITS_LEGS);
        return;
    }
    swd_lean(c, vehicle);
    if (l->what == IS_DYING) {
        l->time += 1.0f;
        swd_move_on(c, vehicle, l->time);
    }
    if (l->what >= SINKS) return;
    vector normal;
    uint32_t kind;
    float deep = v->hover + at[1] - swd_height_under(c, vehicle, PLACE_IN(&v->is.at), &normal, &kind);
    if (-0.03125f > deep) {
        v->speed.y += *VIEW(float, GRAVITY);
        return;
    }
    at[1] -= deep;
    v->speed.x -= v->speed.x * 0.015625f;
    v->speed.z -= v->speed.z * 0.015625f;
    v->speed.y = 0.0f;
}
PORT(8c0b4640) { drive(c, c->r[4]); }

/* Nine seconds after it has died it sinks into the ground, and a second later it is gone. Returns whether it is. */
static int lie(kr_ctx *c, uint32_t vehicle) {
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    if (v->is.number < 0 && MODE <= 10) return 0;
    if (v->burst++ <= 540) return 0;
    if (LEGS(vehicle)->what == LIES) {
        LEGS(vehicle)->what = SINKS;
        v->speed = (vector){0.0f, 0.023283328860998154f, 0.0f};
        v->is.flags |= 0x20000u | GONE;
        return 0;
    }
    if (v->burst <= 600) return 0;
    swd_take_away(c, vehicle);
    return 1;
}

static void breathe(kr_ctx *c, uint32_t vehicle) {
    const struct vehicle *v = VIEW(struct vehicle, vehicle);
    int32_t now = ROARS(vehicle), much = 90 > now ? now : 90;
    ROARS(vehicle) = now + ((v->throttle > 0 ? v->throttle : 0) - much);
    swd_set_pitch(c, v->is.sound, (float)much * 0.011111111380159855f + 1.0f);
}

/* 0x8C0B4E40 */
static int32_t rancor(kr_ctx *c, uint32_t vehicle, uint32_t message, uint32_t argument) {
    ENTER(0x8c0b4e40u);
    FRAME(28);
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    struct legs *l = LEGS(vehicle);
    switch (message) {
    case MAKE: {
        uint32_t made = swd_make(c, vehicle, 0, WITHOUT_FEET + sizeof(struct legs), WITH_SMOOTH_MOVEMENT);
        swd_set_make(c, made, MAKE_OF(RANCOR));
        for (int i = 0; i < 2; i++) LEGS(made)->feet[i] = swd_part(c, made, i);
        EDIT(struct object, made)->flags &= ~(uint32_t)MOVES;
        return (int32_t)made;
    }
    case BEGIN:
        swd_begin_vehicle(c, vehicle);
        swd_begin_movement_at(c, vehicle, STANDING, 0);
        v->is.sound = (uint8_t)swd_play(c, sounds_of(&v->is), 0, FOLLOWS, place_address(vehicle));
        v->is.angles.z = v->is.angles.x = 0.0f;
        return 0;
    case TICK:
        if (l->what < IS_DYING) swd_live(c, vehicle, argument);
        else if (l->what > IS_DYING && lie(c, vehicle)) return -1;
        drive(c, vehicle);
        breathe(c, vehicle);
        return 0;
    case SPECIAL: {
        if (l->what >= IS_DYING) {
            SPEND(100);
            return 0;
        }
        uint32_t piece = IN_FRAME(0), arm = swd_find_mark(c, vehicle, THE_HAND, piece);
        uint32_t hand = swd_make_with_method(c, IS_HAND, v->is.kit, NONE, 0);
        swd_hang_on_piece(c, arm, *VIEW(uint32_t, piece), hand);
        swd_send(c, hand, BEGIN, vehicle);
        swd_change_steps(c, vehicle, STRIKES, 16, FIRES);
        return 0;
    }
    case WOULD_HIT: {
        const struct vehicle *by = VIEW(struct vehicle, argument);
        return 3.125f > swd_distance(c, PLACE_IN(&by->is.at), PLACE_IN(&VIEW(struct object, by->target)->at));
    }
    case REACHED:
        if (l->what != IS_DYING) return 0;
        l->what = LIES;
        return -2;
    case DESTROYED:
        swd_change_steps(c, vehicle, DIES, 16, IS_DYING);
        v->burst = 0;
        return 1;
    }
    return swd_usual_answer(c, vehicle, message, argument);
}
PORT(8c0b4e40) { c->r[0] = (uint32_t)rancor(c, c->r[4], c->r[5], c->r[6]); }
