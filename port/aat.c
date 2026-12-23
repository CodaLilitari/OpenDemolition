/* OpenDemolition's port: the AAT. Its special is a ball of energy from the gun of its turret, which drags along whom it
 * meets until it bursts at the ground.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "effects.h"
#include "match.h"
#include "modules.h"
#include "sound.h"
#include "terrain.h"

#include <math.h>
#include <stdlib.h>

#define IS_BALL      0x8C0AE120u                    /* methods */
#define IS_TURRET    0x8C0AE580u
#define NO_TURN      0x8C0E8BECu                    /* matrix */
#define SPARKS_FLY   0x8C0DEE78u                    /* vector */
#define LEAVES_SMOKE 0x8C0E540Cu                    /* uint8_t */
enum { A_BALL = 1, A_SPARK = 2, A_PUFF = 3 };       /* pieces and sounds of its kit */
enum { SOUND_CAUGHT = 1, SOUND_BALL = 2 };
enum { SOUND_TURRET = 45, SOUND_BURST = 53 };       /* and of all */
enum { GUN_FLASH = 88, BURST = 89, SHOCK_WAVE = 119 };                          /* effects */
#define CATCH_LIGHT 0x8804080u

struct aat {
    struct vehicle is;
    uint32_t turret;                                /* object */
};
_Static_assert(sizeof(struct aat) == 436, "an AAT");

static uint32_t sounds_of(const struct object *o) { return VIEW(struct kit, o->kit)->sounds; }

/* ---- the ball ------------------------------------------------------------------------------------------------------------------------- */

struct ball {
    struct object is;                               /* `phase`: how many ticks it still flies */
    uint32_t owner;
    struct list dragged;                            /* vehicles */
    vector flies;
};
_Static_assert(sizeof(struct ball) == 196, "a ball");
#define DRAGGED(address) ((address) + (uint32_t)offsetof(struct ball, dragged))
enum { ENDS_ITSELF = 19 };                          /* a message that it sends to itself */

static void hurt(kr_ctx *c, const struct ball *b, uint32_t vehicle) {
    swd_hit_by(c, vehicle, b->owner, (uint16_t)b->is.strength >> 1, 50, 3, VIEW(vector, NOWHERE));
}

/* What it drags along flies to its middle. */
static void drag(kr_ctx *c, uint32_t ball) {
    const struct ball *b = VIEW(struct ball, ball);
    const float *at = &b->is.at.m[12];
    if (*VIEW(uint8_t, LEAVES_SMOKE) && !(b->is.phase & 7)) {
        uint32_t puff = swd_make(c, b->is.kit, A_PUFF, sizeof(struct object), WITH_MOVEMENT);
        struct object *p = EDIT(struct object, puff);
        p->kind = 7;
        p->flags = GONE | FACES_US | MOVES;
        p->place = *PLACE_IN(&b->is.at);
        p->method = A_SPLASH;
        swd_show_second(c, puff);
    }
    EACH_NODE(node, DRAGGED(ball), 39) {
        struct vehicle *v = EDIT(struct vehicle, THING_AT(node));
        const float *its = &v->is.at.m[12];
        v->speed.x += (at[0] - its[0]) * 0.03125f - v->speed.x * 0.0625f;
        v->speed.y += (at[1] - its[1]) * 0.03125f - v->speed.y * 0.0625f;
        v->speed.z += (at[2] - its[2]) * 0.03125f - v->speed.z * 0.0625f;
    }
}

static int32_t fly(kr_ctx *c, uint32_t ball) {
    struct ball *b = EDIT(struct ball, ball);
    float *at = &b->is.at.m[12];
    at[0] += b->flies.x;
    at[1] += b->flies.y;
    at[2] += b->flies.z;
    if (--b->is.phase == 0) {
        swd_delete_anywhere(c, ball);
        return -1;
    }
    if (b->dragged.last != DRAGGED(ball)) drag(c, ball);
    if (VIEW(struct ground, swd_ground_of_cell_at(c, at[0], at[2]))->what != GROUND_EDGE &&
        !(at[1] > swd_height_at(c, at[0], at[2]))) return 0;
    swd_send(c, ball, ENDS_ITSELF, 0);
    return -1;
}

/* Vehicles are caught, once each. Anything else but a shot ends it. */
static void meet(kr_ctx *c, uint32_t ball, uint32_t other) {
    const struct ball *b = VIEW(struct ball, ball);
    const struct object *o = VIEW(struct object, other);
    if (o->kind != A_VEHICLE) {
        if (o->kind == A_SHOT) SPEND(16);
        else swd_send(c, ball, ENDS_ITSELF, 0);
        return;
    }
    if (o->flags & (FROZEN | HAS_BURST)) {
        SPEND(50);
        return;
    }
    if (swd_node_of(c, DRAGGED(ball), other)) {
        SPEND(59);
        return;
    }
    vector push = b->flies;
    if (o->number < 0) swd_rumble_softly(c, ~o->number, 255, b->is.phase, 128);
    swd_push_in_world(c, other, &push, PLACE_IN(&b->is.at));
    swd_flash(c, place_address(ball), CATCH_LIGHT);
    swd_sparks_of(c, ball + (uint32_t)offsetof(struct object, at), SPARKS_FLY, b->is.kit, A_SPARK, 32, 1);
    swd_add(c, DRAGGED(ball), other);
    swd_play(c, sounds_of(&b->is), SOUND_CAUGHT, FOLLOWS | RISES_AND_FALLS, place_address(other));
    hurt(c, b, other);
}

static void burst(kr_ctx *c, uint32_t ball) {
    const struct ball *b = VIEW(struct ball, ball);
    swd_play_on(c, b->is.sound, *VIEW(uint32_t, SOUNDS), SOUND_BURST, 0, place_address(ball));
    swd_set_volume(c, b->is.sound, 2.0f);
    swd_effect(c, place_address(ball), BURST);
    float x = b->is.at.m[12], z = b->is.at.m[14];
    uint32_t wave = swd_burst(c, place_address(ball), SHOCK_WAVE, 0);
    swd_stand_on_ground(c, &EDIT(struct object, wave)->at, x, z);
    EACH_NODE(node, DRAGGED(ball), 29) {
        uint32_t vehicle = THING_AT(node);
        hurt(c, b, vehicle);
        int32_t number = VIEW(struct object, vehicle)->number;
        if (number < 0) swd_rumble_softly(c, ~number, 0, 0, 0);
    }
    swd_delete_anywhere(c, ball);
}

/* 0x8C0AE120 */
static int32_t ball(kr_ctx *c, uint32_t object, uint32_t message, uint32_t argument) {
    ENTER(0x8c0ae120u);
    FRAME(52);
    switch (message) {
    case TICK:
        return fly(c, object);
    case TOUCHES:
        meet(c, object, VIEW(struct contact, argument)->other);
        return -1;
    case END:
        swd_empty(c, DRAGGED(object));
        return 0;
    case ENDS_ITSELF:
        burst(c, object);
        return 0;
    }
    return 0;
}
PORT(8c0ae120) { c->r[0] = (uint32_t)ball(c, c->r[4], c->r[5], c->r[6]); }

/* ---- the turret ----------------------------------------------------------------------------------------------------------------------- */

static int32_t no_more_than(int32_t angle, int32_t most) { return angle < -most ? -most : angle > most ? most : angle; }

/* It aims while the special is being charged, an eighth of a turn to each side at most, and then goes back to where it
 * was. That is so at once if it is turned to the left. Its strength is where it wanted to look the last time. */
static void turn(kr_ctx *c, uint32_t turret) {
    struct object *t = EDIT(struct object, turret), *barrel = EDIT(struct object, t->child);
    uint32_t vehicle = t->others[0];
    const struct vehicle *v = VIEW(struct vehicle, vehicle);
    int aims = v->special_charge > 176;
    if (!aims || !v->target) {
        t->angles.y -= t->angles.y * 0.125f;
        barrel->angles.x -= barrel->angles.x * 0.125f;
        if (!aims && 8.0f > t->angles.y && 8.0f > barrel->angles.x) {
            barrel->angles.x = t->angles.y = 0.0f;
            swd_is_not_told(c, turret);
            swd_stop_sound(c, t->sound);
        }
        swd_turn_in_place(c, turret);
        swd_turn_in_place(c, t->child);
        return;
    }
    vector to;
    t->what = 1;
    uint32_t from = swd_in_world(c, turret);
    swd_place_back(c, VIEW(matrix, from), &VIEW(struct object, v->target)->place, &to);
    float aside = (float)no_more_than(swd_angle(c, to.x, to.z), 0x2000);
    t->angles.y += within((aside - t->angles.y) * 0.125f, 1092.0f);
    swd_turn_in_place(c, turret);
    float up = (float)no_more_than(-swd_angle(c, to.y, swd_root(c, to.x * to.x + to.z * to.z)), 0x2000);
    barrel->angles.x += (up - barrel->angles.x) * 0.125f;
    swd_turn_in_place(c, t->child);
    int32_t by = abs(whole(aside - (float)t->strength));
    if (by > 182 && (by > 546 || !swd_plays(c, t->sound)))
        swd_play_on(c, t->sound, *VIEW(uint32_t, SOUNDS), SOUND_TURRET, A_LITTLE_OFF | KEPT, place_address(vehicle));
    t->strength = (int16_t)whole(aside);
}

/* 0x8C0AE580: `argument` is the vehicle, when it begins. */
static void turret(kr_ctx *c, uint32_t object, uint32_t message, uint32_t argument) {
    ENTER(0x8c0ae580u);
    FRAME(56);
    if (message == TICK) {
        turn(c, object);
    } else if (message == BEGIN) {
        struct object *t = EDIT(struct object, object);
        t->others[0] = argument;
        t->sound = (uint8_t)swd_keep_sound(c);
        swd_is_told_now(c, object);
    }
}
PORT(8c0ae580) {
    turret(c, c->r[4], c->r[5], c->r[6]);
    c->r[0] = 0;
}

/* ---- the vehicle ----------------------------------------------------------------------------------------------------------------------- */

static void fire(kr_ctx *c, uint32_t vehicle) {
    const struct vehicle *v = VIEW(struct vehicle, vehicle);
    uint32_t barrel = VIEW(struct object, VIEW(struct aat, vehicle)->turret)->child;
    uint32_t light = swd_make(c, *VIEW(uint32_t, KITS), GUN_FLASH, sizeof(struct object), WITH_MOVEMENT);
    uint32_t ball = swd_make(c, v->is.kit, A_BALL, sizeof(struct ball), WITH_MOVEMENT), muzzle = swd_mark_on(c, barrel, A_MUZZLE);
    matrix from;
    swd_hang_on_piece(c, barrel, muzzle, light);
    swd_moves_now(c, light);
    EDIT(struct object, light)->method = A_LIGHT;
    swd_piece_in_world(c, &from, barrel, muzzle);
    struct ball *b = EDIT(struct ball, ball);
    b->dragged = (struct list){DRAGGED(ball) + 4u, 0, DRAGGED(ball)};           /* empty */
    b->owner = vehicle;
    b->is.flags = FACES_US | IS_TOLD | FACES_US_AS_IT_IS;
    b->is.number = v->is.number;
    b->is.kind = A_WEAPON;
    swd_copy_blocks(c, &b->is.at, VIEW(matrix, NO_TURN), 4);
    *swd_at(ball) = *PLACE_IN(&from);
    b->is.strength = v->special_strength;
    b->is.method = IS_BALL;
    swd_enter_lists(c, ball);
    b->flies = (vector){from.m[8] * 0.5f, from.m[9] * 0.5f, from.m[10] * 0.5f};
    b->is.phase = 180;
    b->is.sound = (uint8_t)swd_play(c, sounds_of(&b->is), SOUND_BALL, KEPT, place_address(ball));
    vector push = {-from.m[8] * 0.125f, -from.m[9] * 0.125f, -from.m[10] * 0.125f};
    swd_push_in_world(c, vehicle, &push, PLACE_IN(&from));
}

/* 0x8C0AE820 */
static int32_t aat(kr_ctx *c, uint32_t vehicle, uint32_t message, uint32_t argument) {
    ENTER(0x8c0ae820u);
    FRAME(132);
    switch (message) {
    case MAKE:
        return (int32_t)swd_make_on_four(c, swd_make(c, vehicle, 0, sizeof(struct aat), WITH_MOVEMENT), MAKE_OF(AAT), 48, 64);
    case BEGIN: {
        swd_begin_vehicle(c, vehicle);
        uint32_t turret = EDIT(struct aat, vehicle)->turret = swd_part(c, vehicle, 1);
        EDIT(struct object, turret)->method = IS_TURRET;
        swd_start_engine(c, vehicle);
        return 0;
    }
    case TICK: {
        uint32_t wishes = swd_live(c, vehicle, argument);
        swd_drive_on_four(c, vehicle);
        const struct aat *a = VIEW(struct aat, vehicle);
        if (a->is.special_charge > 176 && !(VIEW(struct object, a->turret)->flags & IS_TOLD)) swd_send(c, a->turret, BEGIN, vehicle);
        if (argument) swd_engine_sounds(c, vehicle, wishes);
        else SPEND(40);
        return 0;
    }
    case SPECIAL:
        fire(c, vehicle);
        return 0;
    case WOULD_HIT: {
        vector to = swd_target_from(c, argument);
        return swd_is_ahead(&to, 10.0f, 8);
    }
    }
    return swd_usual_answer(c, vehicle, message, argument);
}
PORT(8c0ae820) { c->r[0] = (uint32_t)aat(c, c->r[4], c->r[5], c->r[6]); }
