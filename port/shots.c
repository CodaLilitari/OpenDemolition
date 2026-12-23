/* OpenDemolition's port: shots, and the gun that every vehicle has.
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
#include <stdlib.h>

#define NO_TURN 0x8C0E8BECu                         /* matrix */


/* ---- any shot --------------------------------------------------------------------------------------------------------- */

static void belongs_to(uint32_t shot, uint32_t owner) {
    struct shot *s = EDIT(struct shot, shot);
    s->owner = owner;
    s->is.flags = HAS_OWNER;
    s->is.number = VIEW(struct object, owner)->number;
    s->is.kind = A_SHOT;
}
static void is_where_it_is(uint32_t shot) {
    struct object *s = EDIT(struct object, shot);
    s->place = *PLACE_IN(&s->at);
}

/* 0x8C084CA0 */
uint32_t swd_make_shot(kr_ctx *c, uint32_t owner, uint32_t weapon, int32_t piece, uint32_t bytes, uint32_t light) {
    ENTER(0x8c084ca0u);
    FRAME(28);
    uint32_t kit = VIEW(struct object, weapon)->kit, muzzle = kit ? swd_mark_on(c, weapon, A_MUZZLE) : 0;
    uint32_t shot = piece < 0 ? swd_make_empty(c, bytes) : swd_make(c, kit, (uint16_t)piece, bytes, WITH_MOVEMENT);
    belongs_to(shot, owner);
    matrix *at = &EDIT(struct object, shot)->at;
    if (muzzle) {
        swd_piece_in_world(c, at, weapon, muzzle);
    } else {
        uint32_t there = swd_in_world(c, weapon);
        swd_copy_blocks(c, at, VIEW(matrix, there), 4);
    }
    is_where_it_is(shot);
    if (light) swd_hang_on_piece(c, weapon, muzzle, light);
    return shot;
}
PORT(8c084ca0) {
    c->r[0] = swd_make_shot(c, c->r[4], c->r[5], (int16_t)c->r[6], c->r[7], *VIEW(uint32_t, c->r[15]));
}

/* 0x8C084DC0: for one that has been made already. It begins in the middle of the weapon. */
static void begin_at(kr_ctx *c, uint32_t owner, uint32_t weapon, uint32_t shot, uint32_t light) {
    ENTER(0x8c084dc0u);
    FRAME(20);
    belongs_to(shot, owner);
    uint32_t there = swd_in_world(c, weapon);
    swd_copy_blocks(c, &EDIT(struct object, shot)->at, VIEW(matrix, there), 4);
    is_where_it_is(shot);
    if (!light) return;
    swd_no_turn(c, &EDIT(struct object, light)->at);
    swd_hang_last(c, weapon, light);
}
PORT(8c084dc0) { begin_at(c, c->r[4], c->r[5], c->r[6], c->r[7]); }

/* 0x8C0851C0 */
int swd_aim_shot(kr_ctx *c, uint32_t shot, uint32_t target, int far) {
    ENTER(0x8c0851c0u);
    FRAME(116);
    if (!target || !(VIEW(struct object, target)->flags & CAN_BE_SEEN)) return 0;
    vector to, ahead;
    uint32_t from = swd_in_world(c, shot);
    swd_place_back(c, VIEW(matrix, from), PLACE_IN(&VIEW(struct object, target)->at), &to);
    float aside = fabsf(to.x);
    if (!(to.z > aside) || !(to.z > fabsf(to.y))) return 0;
    int straight = to.z > 3.0f * aside;
    matrix turn = {{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1}};
    if (far || straight) {
        swd_direction(c, &to, &ahead);
        swd_face(c, &turn, &ahead);
    } else {
        swd_copy_blocks(c, &turn, VIEW(matrix, NO_TURN), 4);
        to.x = 0.0f;
        swd_direction(c, &to, &ahead);
        turn.m[5] = turn.m[10] = ahead.z;
        turn.m[9] = ahead.y;
        turn.m[6] = -ahead.y;
    }
    swd_turn_own(c, &EDIT(struct object, shot)->at, &turn);
    return straight;
}
PORT(8c0851c0) { c->r[0] = (uint32_t)swd_aim_shot(c, c->r[4], c->r[5], c->r[6] != 0); }

/* 0x8C084E60: a vehicle gets a push, and it can be heard and seen. A shot flies through a weapon, and through a weaker
 * shot than itself. */
int swd_shot_hits(kr_ctx *c, uint32_t shot, const struct contact *contact, uint32_t effect, int32_t sound) {
    ENTER(0x8c084e60u);
    FRAME(36);
    const struct shot *s = VIEW(struct shot, shot);
    uint32_t vehicle = 0;
    if (contact) {
        const struct object *part = VIEW(struct object, contact->other_part);
        if (part->kind == A_WEAPON || (part->kind == A_SHOT && (uint16_t)part->strength < (uint16_t)s->is.strength)) return 0;
        if (VIEW(struct object, contact->other)->kind == A_VEHICLE) vehicle = contact->other;
    }
    if (vehicle) {
        const struct vehicle *v = VIEW(struct vehicle, vehicle);
        float hard = (float)(uint16_t)s->is.strength * 0.5f / v->mass;
        vector push = {within(hard * s->flies.x * 0.0078125f, 0.0625f), within(hard * s->flies.y * 0.0078125f, 0.0625f),
                       within(hard * s->flies.z * 0.0078125f, 0.0625f)};
        swd_push_in_world(c, vehicle, &push, PLACE_IN(&s->is.at));
        if (v->is.number < 0) swd_rumble_softly(c, ~v->is.number, 255, 2, 128);
    }
    if (sound >= 0) {
        uint32_t voice = swd_play(c, *VIEW(uint32_t, SOUNDS), (uint32_t)sound, 1, place_address(shot));
        if (vehicle && VIEW(struct vehicle, vehicle)->shield > 0) swd_set_volume(c, voice, 0.5f);
    }
    if (effect) swd_effect(c, place_address(shot), effect);
    return 1;
}
PORT(8c084e60) {
    c->r[0] = (uint32_t)swd_shot_hits(c, c->r[4], c->r[5] ? VIEW(struct contact, c->r[5]) : NULL, (uint16_t)c->r[6], (int16_t)c->r[7]);
}

/* 0x8C085000: and that is its end */
int32_t swd_shot_ends(kr_ctx *c, uint32_t shot, const struct contact *contact, uint32_t effect, int32_t sound) {
    ENTER(0x8c085000u);
    FRAME(8);
    if (!swd_shot_hits(c, shot, contact, effect, sound)) return 0;
    swd_delete_anywhere(c, shot);
    return -1;
}
PORT(8c085000) {
    c->r[0] = (uint32_t)swd_shot_ends(c, c->r[4], c->r[5] ? VIEW(struct contact, c->r[5]) : NULL, c->r[6] & 0xFFFFu, (int16_t)c->r[7]);
}

/* ---- the gun -------------------------------------------------------------------------------------------------------------- */

struct gun { uint16_t light, hit, shot[2], unknown; };                          /* pieces, but for the hit, an effect */
_Static_assert(sizeof(struct gun) == 10, "a gun");
#define GUNS     0x8C0E91DEu
static const struct gun *gun_of(uint32_t which) { return VIEW(struct gun, GUNS + 10u * which); }

/* 0x8C085040: its shot, until it hits something, the ground, or has flown long enough */
static int32_t gun_shot(kr_ctx *c, uint32_t shot, uint32_t message, uint32_t argument) {
    ENTER(0x8c085040u);
    FRAME(20);
    struct shot *s = EDIT(struct shot, shot);
    if (message == TICK) {
        float *at = &s->is.at.m[12];
        if (!(at[1] > swd_height_at(c, at[0], at[2]))) {
            at[0] += s->flies.x;
            at[1] += s->flies.y;
            at[2] += s->flies.z;
            if (--s->left) return 0;
            swd_delete_anywhere(c, shot);
            return -1;
        }
    } else if (message != TOUCHES || VIEW(struct object, VIEW(struct contact, argument)->other_part)->kind == A_WEAPON) {
        return 0;
    }
    uint32_t spark = swd_effect(c, place_address(shot), gun_of(s->is.what)->hit);
    EDIT(struct object, spark)->flags |= FACES_US_AS_IT_IS;
    EDIT(struct object, spark)->angles.z = (float)swd_random(c);
    swd_put_in_place(c, spark);
    swd_play(c, *VIEW(uint32_t, SOUNDS), 54, 1, place_address(shot));
    swd_delete_anywhere(c, shot);
    return -1;
}
PORT(8c085040) { c->r[0] = (uint32_t)gun_shot(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C0852E0 */
void swd_fire_gun(kr_ctx *c, uint32_t vehicle, uint32_t barrel, uint32_t target, uint32_t strong) {
    ENTER(0x8c0852e0u);
    FRAME(52);
    const struct vehicle *v = VIEW(struct vehicle, vehicle);
    uint32_t which = VIEW(struct make, MAKES + 44u * v->which)->gun, kit = *VIEW(uint32_t, KITS);
    uint32_t light = swd_make(c, kit, gun_of(which)->light, sizeof(struct object), WITH_MOVEMENT);
    uint32_t shot = swd_make(c, kit, gun_of(which)->shot[strong], sizeof(struct shot), WITH_MOVEMENT);
    begin_at(c, vehicle, barrel, shot, light);
    struct shot *s = EDIT(struct shot, shot);
    s->is.what = (uint8_t)which;
    s->is.flags = STAYS | IS_TOLD | MOVES;
    s->is.strength = strengths_of(THE_GUN)->takes[strong];
    s->is.full_strength = strengths_of(THE_GUN)->goes_in[strong];
    s->is.method = GUN_SHOT;
    s->left = (int16_t)(25u * strong + 50u);
    if (strong) {
        s->is.flags |= HAS_OWNER;
        s->owner = vehicle;
    }
    if (swd_aim_shot(c, shot, target, (VIEW(struct object, barrel)->flags & AIMED) != 0)) EDIT(struct object, barrel)->flags |= AIMED;
    s->flies = (vector){s->is.at.m[8] * 0.5f + v->speed.x, s->is.at.m[9] * 0.5f + v->speed.y, s->is.at.m[10] * 0.5f + v->speed.z};
    swd_enter_lists(c, shot);
    EDIT(struct object, light)->method = A_LIGHT;
    swd_moves_now(c, light);
    swd_play(c, *VIEW(uint32_t, SOUNDS), 40, 1, place_address(shot));
}
PORT(8c0852e0) { swd_fire_gun(c, c->r[4], c->r[5], c->r[6], c->r[7]); }

/* 0x8C0854A0: the gun itself. How far it is charged says how many shots it fires, one after the other: `what` is how strong
 * they are, and full_strength how many are left. Some have two barrels, which are the gun and an object without anything. */
#define BARREL 0x8011u                              /* mark on a vehicle where the second one is */
static int32_t fire_one(kr_ctx *c, uint32_t gun, uint32_t vehicle) {
    struct object *g = EDIT(struct object, gun);
    if (!vehicle) vehicle = swd_topmost(c, gun);
    uint32_t second = g->others[0], barrel = gun;
    if (second && ++EDIT(struct object, second)->what & 1) barrel = second;
    swd_fire_gun(c, vehicle, barrel, VIEW(struct vehicle, vehicle)->target, (uint32_t)(int8_t)g->what);
    if (second) g->flags = EDIT(struct object, second)->flags |= g->flags;
    if (--g->full_strength) swd_set_timer(c, gun, 8);
    return strengths_of(THE_GUN)->rest;
}

/* From 3 for a target straight ahead down to 1 */
static int32_t would_hit(kr_ctx *c, uint32_t vehicle) {
    const struct vehicle *v = VIEW(struct vehicle, vehicle);
    vector to;
    swd_place_back(c, &v->is.at, PLACE_IN(&VIEW(struct object, v->target)->at), &to);
    if (!(to.z > 0.0f) || !(15.625f > to.z) || !(to.z > (float)(abs(whole(to.x)) * 6))) return 0;
    float aside = fabsf(to.x);
    return whole(3.0f - (aside + aside) / to.z);
}

static int32_t gun(kr_ctx *c, uint32_t object, uint32_t message, uint32_t argument) {
    ENTER(0x8c0854a0u);
    FRAME(40);
    struct object *g = EDIT(struct object, object);
    switch (message) {
    case FIRE:
        if (g->full_strength) return 0;
        g->what = VIEW(struct vehicle, argument)->special_charge >> 6;
        g->full_strength = (int16_t)(g->what + 1);
        g->flags &= ~(uint32_t)AIMED;
        if (g->others[0]) EDIT(struct object, g->others[0])->flags &= ~(uint32_t)AIMED;
        return fire_one(c, object, argument);
    case TIME_IS_UP:
        return fire_one(c, object, argument);
    case WOULD_HIT:
        return would_hit(c, argument);
    case TAKEN: {
        uint32_t piece = IN_FRAME(16), on = swd_find_mark(c, argument, BARREL, piece);
        if (on) {
            uint32_t second = swd_make_empty(c, sizeof(struct object));
            swd_hang_on_piece(c, on, *VIEW(uint32_t, piece), second);
            g->others[0] = second;
        }
        return 0;
    }
    }
    return 0;
}
PORT(8c0854a0) { c->r[0] = (uint32_t)gun(c, c->r[4], c->r[5], c->r[6]); }
