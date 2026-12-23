/* OpenDemolition's port: the Sith Speeder. Its special is the driver's lightsaber, which turns around the vehicle. It hits
 * whoever comes near, takes a weapon or a helper from him, and sends shots back.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "effects.h"
#include "match.h"
#include "modules.h"
#include "sound.h"

#define IS_SABER   0x8C0B8240u                      /* methods */
#define CAN_BE_HIT 0x8C079180u                      /* damage.c */
#define SPARKS_FLY 0x8C0DEF30u                      /* vector */
enum { A_SABER = 1 };                               /* piece and sounds of its kit */
enum { SOUND_LIT = 1, SOUND_GOES_OUT = 2, SOUND_HITS = 3 };
enum { SABER_SPARKS = 78 };
enum { RIDES = 2 };                                 /* its movement */
#define THE_HAND 0x801Fu                            /* mark on it */
#define HIT_LIGHT 0x8FFFFFFu

/* ---- the lightsaber ------------------------------------------------------------------------------------------------------------------------ */

/* A shot that hangs on the vehicle. `what` counts how often its movement has ended: it is lit, turns 45 times and goes
 * out. `phase` has a bit for each of the last times in which it has hit something. */
static void begin_saber(kr_ctx *c, uint32_t saber, uint32_t vehicle) {
    struct shot *s = EDIT(struct shot, saber);
    s->is.flags = FROM_WEAPON | FROM_SPECIAL | HAS_OWNER;
    s->is.kind = A_SHOT;
    s->is.strength = (int16_t)((uint16_t)VIEW(struct vehicle, vehicle)->special_strength >> 1);
    s->is.full_strength = 50;
    s->is.far_from = 1.0f;
    struct object *blade = EDIT(struct object, s->is.child);
    blade->far_model = blade->model;
    s->is.others[0] = vehicle;
    s->owner = vehicle;
    swd_note_bounds(c, vehicle);
    swd_play(c, VIEW(struct kit, s->is.kit)->sounds, SOUND_LIT, 0, place_address(vehicle));
    swd_moves_now(c, saber);
}

static int32_t go_on(kr_ctx *c, uint32_t saber) {
    struct object *s = EDIT(struct object, saber);
    int8_t times = (int8_t)s->what++;
    if (times == 46) {
        swd_delete_part(c, saber);
        return -2;
    }
    if (times == 0) {
        swd_begin_movement(c, saber, 1);
    } else if (times == 45) {
        swd_begin_movement(c, saber, 2);
        swd_play(c, VIEW(struct kit, s->kit)->sounds, SOUND_GOES_OUT, 0, place_address(s->others[0]));
        EDIT(struct object, s->others[0])->flags &= ~(uint32_t)BOUNDS_HANG_ON;
    }
    s->phase = (uint8_t)(s->phase << 1);
    return 0;
}

/* What it touches with its box can only be a shot, and goes back. With the blade it hits, half as hard each time. The game
 * writes where it has touched over the contact, so that if it knows that, it is the blade itself that `contact` calls the
 * first object, and nobody loses anything. */
static int32_t hit(kr_ctx *c, uint32_t saber, uint32_t contact) {
    const struct contact *k = VIEW(struct contact, contact);
    const struct bounds *b = VIEW(struct bounds, k->bounds);
    if (b->kind == BOX && b->how == 1) {
        struct shot *o = EDIT(struct shot, k->other);
        if (o->is.kind == A_SHOT && o->is.method == GUN_SHOT) {
            o->flies.x = -o->flies.x;
            o->flies.z = -o->flies.z;
        }
        return 1;
    }
    struct object *s = EDIT(struct object, saber);
    uint32_t in_world = swd_in_world(c, saber), place = contact + (uint32_t)offsetof(struct touch, place);
    vector *middle = EDIT(vector, in_world + 48u), *at = EDIT(vector, place);
    if (swd_find_touch(c, saber, contact)) {
        swd_place(c, VIEW(matrix, in_world), at, at);
        *middle = *at;
    } else {
        *at = *middle;
    }
    s->strength = (int16_t)((uint16_t)s->strength >> 1);
    if (!(s->phase & 3)) {
        swd_flash(c, place, HIT_LIGHT);
        swd_sparks(c, in_world, SPARKS_FLY, SABER_SPARKS, 16, 1);
        swd_play(c, VIEW(struct kit, s->kit)->sounds, SOUND_HITS, 0, place);
        uint32_t other = k->other;
        const struct vehicle *v = VIEW(struct vehicle, other);
        if (VIEW(struct object, other)->kind == A_VEHICLE) {
            if (v->weapon) swd_drop_weapon(c, other);
            else swd_drop_helper(c, other);
            if (v->is.number < 0) swd_rumble_once(c, ~v->is.number, 8);
        }
    }
    s->phase |= 1;
    return 1;
}

/* 0x8C0B8240: `argument` is the vehicle, when it begins. */
static int32_t saber(kr_ctx *c, uint32_t object, uint32_t message, uint32_t argument) {
    ENTER(0x8c0b8240u);
    FRAME(24);
    switch (message) {
    case HOW_LARGE:
        return sizeof(struct shot);
    case BEGIN:
        begin_saber(c, object, argument);
        return 0;
    case REACHED:
        return go_on(c, object);
    case TOUCHES:
        return hit(c, object, argument);
    }
    return 0;
}
PORT(8c0b8240) { c->r[0] = (uint32_t)saber(c, c->r[4], c->r[5], c->r[6]); }

/* ---- the vehicle --------------------------------------------------------------------------------------------------------------------------- */

static void begin(kr_ctx *c, uint32_t vehicle) {
    uint32_t driver = swd_part(c, vehicle, 0);
    if (driver) {
        EDIT(struct object, driver)->method = CAN_BE_HIT;
        swd_begin_movement(c, driver, 0);
        swd_moves_now(c, driver);
    }
    swd_moves_no_more(c, vehicle);
    swd_begin_movement_at(c, vehicle, RIDES, 0);
    swd_begin_vehicle(c, vehicle);
    ON_TWO(vehicle)->leans = 0.03125f;
    ON_TWO(vehicle)->step = 1.0f;
    swd_set_springs(vehicle, 64, 128);
    swd_start_engine(c, vehicle);
}

/* 0x8C0B8580 */
static int32_t sith_speeder(kr_ctx *c, uint32_t vehicle, uint32_t message, uint32_t argument) {
    ENTER(0x8c0b8580u);
    FRAME(16);
    const struct vehicle *v = VIEW(struct vehicle, vehicle);
    switch (message) {
    case MAKE:
        return (int32_t)swd_make_on_two(c, swd_make(c, vehicle, 0, BYTES_ON_TWO, WITH_SMOOTH_MOVEMENT), MAKE_OF(SITH_SPEEDER));
    case BEGIN:
        begin(c, vehicle);
        return 0;
    case TICK: {
        struct on_two *t = ON_TWO(vehicle);
        uint32_t wishes = swd_live(c, vehicle, argument);
        swd_drive_on_two(c, vehicle);
        t->step += (v->steer * 6.0f + 1.0f - t->step) * 0.125f;
        if (!argument) {
            SPEND(36);
            return 0;
        }
        swd_move_on(c, vehicle, t->step + t->step);
        swd_engine_sounds(c, vehicle, wishes);
        return 0;
    }
    case SPECIAL: {
        uint32_t saber = swd_make_with_method(c, IS_SABER, v->is.kit, A_SABER, WITH_MOVEMENT);
        swd_hang_on_piece(c, vehicle, swd_mark_on(c, vehicle, THE_HAND), saber);
        swd_send(c, saber, BEGIN, vehicle);
        EDIT(struct object, vehicle)->flags |= BOUNDS_HANG_ON;
        return 0;
    }
    case WOULD_HIT: {
        const struct vehicle *by = VIEW(struct vehicle, argument);
        return 2.5f > swd_distance(c, &by->is.place, &VIEW(struct object, by->target)->place);
    }
    case TOUCHES:
        return swd_tell_part(c, vehicle, argument) ? 0 : swd_touch(c, vehicle, vehicle, argument);
    }
    return swd_usual_answer(c, vehicle, message, argument);
}
PORT(8c0b8580) { c->r[0] = (uint32_t)sith_speeder(c, c->r[4], c->r[5], c->r[6]); }
