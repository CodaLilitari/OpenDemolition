/* OpenDemolition's port: the Speeder Bike. Its special is a grenade that the driver throws in a curve. Whom it meets burns
 * for five seconds.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "effects.h"
#include "match.h"
#include "modules.h"
#include "sound.h"
#include "terrain.h"

#define BURNS      0x8C0B76E0u                      /* methods */
#define IS_BANG    0x8C0B7880u
#define IS_GRENADE 0x8C0B7A80u
#define SHAKES     0x8C07AD20u                      /* quake.c */
#define ONLY_FLIES 0x8C08FFC0u                      /* effects.c */
#define CAN_BE_HIT 0x8C0791E0u                      /* damage.c */
#define NO_TURN    0x8C0E8BECu                      /* matrix */
#define SPARKS_FLY 0x8C0DEF18u                      /* vector */
enum { A_GRENADE = 1, A_BANG = 2 };                 /* pieces and sounds of its kit */
enum { SOUND_BANG = 1, SOUND_THROWN = 2 };
enum { A_PUFF = 73, FIRE_SPARKS = 78, BANG_HITS = 95 };                         /* effects */
enum { RIDES = 2, THROWS = 4 };                     /* its movements */
enum { THE_HANDLE = 0 };                            /* its part, */
#define THE_HAND 0x801Fu                            /* and a mark on one of them */
#define BANG_LIGHT 0x20080FFu
#define FAST 0.37253326177597046f                   /* cells a tick */

/* ---- the bang ------------------------------------------------------------------------------------------------------------------------------ */

/* 0x8C0B76E0: a fire that hangs on a vehicle. It is a struct smoke that takes strength with each puff. */
static int32_t fire(kr_ctx *c, uint32_t object, uint32_t message) {
    ENTER(0x8c0b76e0u);
    struct smoke *f = EDIT(struct smoke, object);
    if (message == TIME_IS_UP) {
        swd_topmost(c, object);
        swd_stop_sound(c, f->is.sound);
        swd_take_off(c, object);
        swd_delete(c, object);
        return -1;
    }
    if (message != TICK) return 0;
    if (f->waits-- != 0) {
        SPEND(26);
        return 0;
    }
    uint32_t puff = swd_make(c, f->kit, f->which, 208, WITH_MOVEMENT);
    uint32_t turn = (uint32_t)whole((float)(uint16_t)swd_random(c)) & 0xFFFFu;
    struct part *p = EDIT(struct part, puff);
    p->is.flags |= FACES_US | GONE | FACES_US_AS_IT_IS | MOVES;
    p->flies.x = f->wide * kr_turn_sine(turn);
    p->flies.z = f->wide * kr_turn_sine(turn + 0x4000u);
    p->flies.y = (float)swd_random(c) * f->up * 0.000030517578125f + f->up;
    p->is.place = *VIEW(vector, swd_place_in_world(c, object));
    p->is.method = ONLY_FLIES;
    swd_show_second(c, puff);
    swd_is_told_now(c, puff);
    f->waits = f->each;
    swd_take(c, swd_topmost(c, object), 1, 100, PLACE_IN(&f->is.at));
    return 0;
}
PORT(8c0b76e0) { c->r[0] = (uint32_t)fire(c, c->r[4], c->r[5]); }

static void set_on_fire(kr_ctx *c, uint32_t bang, uint32_t vehicle) {
    const struct object *v = VIEW(struct object, vehicle);
    uint32_t object = swd_make_empty(c, sizeof(struct smoke));
    struct smoke *f = EDIT(struct smoke, object);
    f->is.flags |= GONE;
    f->is.method = BURNS;
    f->kit = *VIEW(uint32_t, KITS);
    f->which = A_PUFF;
    f->each = 6;
    f->is.strength = 1;
    swd_no_turn(c, &f->is.at);
    f->wide = 0.0078125f;
    f->up = -0.0234375f;
    f->unknown_b4[0] = 0;
    swd_hang_first(c, vehicle, object);
    swd_is_told_now(c, object);
    swd_set_timer(c, object, 300);
    swd_sparks(c, bang + (uint32_t)offsetof(struct object, at), SPARKS_FLY, FIRE_SPARKS, 16, 1);
    if (v->number >= 0) return;
    swd_send(c, swd_make_with_method(c, SHAKES, 0, NONE, 0), BEGIN, vehicle);
    swd_rumble_softly(c, ~v->number, 255, 4, 4);
}

/* 0x8C0B7880: a shot that stays where it is. It hits for a tick or two, and then can still be seen until its movement
 * ends. */
static int32_t bang(kr_ctx *c, uint32_t object, uint32_t message, uint32_t argument) {
    ENTER(0x8c0b7880u);
    struct object *b = EDIT(struct object, object);
    if (message == TIME_IS_UP) {
        b->flags |= GONE;
        return 0;
    }
    if (message == REACHED) {
        swd_delete_anywhere(c, object);
        return -2;
    }
    if (message != TOUCHES) {
        if (message > TOUCHES) SPEND(15);
        return 0;
    }
    uint32_t other = VIEW(struct contact, argument)->other;
    WITH_ROOM(place, sizeof(vector)) {
        *EDIT(vector, place) = *PLACE_IN(&b->at);
        if (VIEW(struct object, other)->kind == A_VEHICLE) set_on_fire(c, object, other);
        else if (swd_find_touch(c, object, argument)) swd_place(c, &b->at, &VIEW(struct touch, argument)->place, EDIT(vector, place));
        swd_effect(c, place, BANG_HITS);
    }
    return 0;
}
PORT(8c0b7880) { c->r[0] = (uint32_t)bang(c, c->r[4], c->r[5], c->r[6]); }

/* ---- the grenade --------------------------------------------------------------------------------------------------------------------------- */

static int32_t burst(kr_ctx *c, uint32_t grenade, uint32_t ticks) {
    const struct shot *g = VIEW(struct shot, grenade);
    uint32_t object = swd_make(c, g->is.kit, A_BANG, sizeof(struct shot), WITH_MOVEMENT);
    struct shot *b = EDIT(struct shot, object);
    b->is.method = IS_BANG;
    b->is.number = g->is.number;
    b->is.kind = A_SHOT;
    swd_copy_blocks(c, &b->is.at, &g->is.at, 4);
    b->is.flags = FROM_WEAPON | FROM_SPECIAL | HAS_OWNER | MOVES;
    b->is.strength = VIEW(struct vehicle, g->owner)->special_strength;
    b->is.full_strength = 50;
    b->owner = g->owner;
    for (uint32_t part = b->is.child; part;) {
        EDIT(struct object, part)->flags = FACES_US | FACES_US_AS_IT_IS;
        part = VIEW(struct object, part)->sibling;
        if (part) SPEND(4);
    }
    swd_enter_lists(c, object);
    swd_set_timer(c, object, ticks);
    swd_play(c, VIEW(struct kit, g->is.kit)->sounds, SOUND_BANG, A_LITTLE_OFF, place_address(grenade));
    swd_flash(c, place_address(grenade), BANG_LIGHT);
    swd_delete_anywhere(c, grenade);
    return -2;
}

/* It leaves the hand, and falls on its way to the target. */
static void throw(kr_ctx *c, uint32_t grenade) {
    struct shot *g = EDIT(struct shot, grenade);
    const struct vehicle *v = VIEW(struct vehicle, g->owner);
    float *at = &g->is.at.m[12];
    swd_let_go(c, grenade);
    if (v->target) {
        const vector *there = &VIEW(struct object, v->target)->place;
        vector to = {there->x - at[0], there->y - at[1], there->z - at[2]};
        swd_turn_back(c, &v->is.at, &to, &to);
        float far = swd_root(c, to.x * to.x + to.z * to.z);
        g->is.angles.x = (float)-swd_angle(c, to.y * FAST / far - 0.0032767627853900194f * far, FAST);
        int32_t aside = swd_angle(c, to.x, to.z);
        g->is.angles.y = (float)(aside < -0x2000 ? -0x2000 : aside > 0x2000 ? 0x2000 : aside);
        swd_turn_in_place(c, grenade);
        swd_turn_world(c, &v->is.at, &g->is.at);
    }
    g->is.flags |= IS_TOLD | MOVES;
    swd_enter_lists(c, grenade);
    g->flies = (vector){g->is.at.m[8] * FAST, g->is.at.m[9] * FAST, g->is.at.m[10] * FAST};
    swd_copy_turn(c, &g->is.at, VIEW(matrix, NO_TURN), 6, 14);
    g->left = 4;
    swd_play(c, VIEW(struct kit, g->is.kit)->sounds, SOUND_THROWN, 0, place_address(grenade));
}

/* 0x8C0B7A80 */
static int32_t grenade(kr_ctx *c, uint32_t object, uint32_t message) {
    ENTER(0x8c0b7a80u);
    struct shot *g = EDIT(struct shot, object);
    float *at = &g->is.at.m[12];
    if (message == TOUCHES) return burst(c, object, 2);
    if (message == TIME_IS_UP) throw(c, object);
    if (message != TICK) return 0;
    at[0] += g->flies.x;
    at[1] += g->flies.y;
    at[2] += g->flies.z;
    g->flies.y += 0.00244140625f;
    float ground = swd_height_at(c, at[0], at[2]);
    if (ground > at[1]) {
        SPEND(51);
        return 0;
    }
    at[1] = ground;
    return burst(c, object, 1);
}
PORT(8c0b7a80) { c->r[0] = (uint32_t)grenade(c, c->r[4], c->r[5]); }

/* ---- the vehicle --------------------------------------------------------------------------------------------------------------------------- */

static void take_grenade(kr_ctx *c, uint32_t vehicle) {
    const struct object *v = VIEW(struct object, vehicle);
    uint32_t grenade = swd_make(c, v->kit, A_GRENADE, sizeof(struct shot), WITH_MOVEMENT);
    WITH_ROOM(piece, 4) {
        uint32_t hand = swd_find_mark(c, vehicle, THE_HAND, piece);
        struct shot *g = EDIT(struct shot, grenade);
        g->is.number = v->number;
        g->is.method = IS_GRENADE;
        g->is.flags = FACES_US | FACES_US_AS_IT_IS;
        g->owner = vehicle;
        swd_go_over_to(c, vehicle, THROWS, 8);
        swd_hang_on_piece(c, hand, *VIEW(uint32_t, piece), grenade);
    }
    swd_set_timer(c, grenade, 18);
    swd_moves_now(c, vehicle);
}

static void begin(kr_ctx *c, uint32_t vehicle) {
    swd_moves_no_more(c, vehicle);
    swd_begin_movement_at(c, vehicle, RIDES, 0);
    ON_TWO(vehicle)->parts[THE_HANDLE] = swd_part(c, vehicle, 1);       /* behind the last byte that it has asked for */
    uint32_t driver = swd_part(c, vehicle, 0);
    if (driver) {
        EDIT(struct object, driver)->method = CAN_BE_HIT;
        swd_begin_movement(c, driver, 0);
        swd_moves_now(c, driver);
    }
    swd_begin_vehicle(c, vehicle);
    ON_TWO(vehicle)->leans = 0.03125f;
    swd_set_springs(vehicle, 64, 128);
    swd_start_engine(c, vehicle);
}

/* The driver leans into the curves, and what he holds on to turns with the throttle. */
static void tick(kr_ctx *c, uint32_t vehicle, uint32_t first) {
    const struct vehicle *v = VIEW(struct vehicle, vehicle);
    struct on_two *t = ON_TWO(vehicle);
    uint32_t wishes = swd_live(c, vehicle, first), handle = t->parts[THE_HANDLE];
    swd_drive_on_two(c, vehicle);
    int32_t throttle = v->throttle > 0 ? v->throttle : 0;
    float *angle = &EDIT(struct object, handle)->angles.x;
    int32_t by = whole(((float)(throttle * 0x31C7 / 128) + *angle) * 0.125f);
    if (by) {
        *angle -= (float)by;
        swd_turn_in_place(c, handle);
    }
    if (!(v->is.flags & MOVES)) {
        t->step += (1.0f - v->steer * 6.0f - t->step) * 0.125f;
        if (first) swd_move_on(c, vehicle, t->step + t->step);
    }
    if (first) swd_engine_sounds(c, vehicle, wishes);
    else SPEND(76);
}

/* 0x8C0B7DA0 */
static int32_t speeder_bike(kr_ctx *c, uint32_t vehicle, uint32_t message, uint32_t argument) {
    ENTER(0x8c0b7da0u);
    switch (message) {
    case MAKE:
        return (int32_t)swd_make_on_two(c, swd_make(c, vehicle, 0, BYTES_ON_TWO, WITH_SMOOTH_MOVEMENT), MAKE_OF(SPEEDER_BIKE));
    case BEGIN:
        begin(c, vehicle);
        return 0;
    case TICK:
        tick(c, vehicle, argument);
        return 0;
    case REACHED:                                   /* He has thrown. */
        swd_begin_movement_at(c, vehicle, RIDES, 0);
        swd_moves_no_more(c, vehicle);
        return -2;
    case SPECIAL:
        take_grenade(c, vehicle);
        return 0;
    case WOULD_HIT: {
        vector to = swd_target_from(c, argument);
        return swd_is_ahead(&to, 5.0f, 3);
    }
    }
    return swd_usual_answer(c, vehicle, message, argument);
}
PORT(8c0b7da0) { c->r[0] = (uint32_t)speeder_bike(c, c->r[4], c->r[5], c->r[6]); }
