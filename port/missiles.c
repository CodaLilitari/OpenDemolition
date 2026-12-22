/* OpenDemolition's port: Concussion Missiles. They steer to what they were fired at. Charged once, twice and three times
 * the weapon fires one, two and three of them, and then a single one that lets go of its own missile when it is far
 * enough away. What that hits cannot move for a second.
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

enum { SOUND_FIRED = 42, SOUND_FAR_FIRED = 43, SOUND_BANG = 55 };
enum { SMOKE = 36, BURST = 90, BURST_IN_AIR = 91 };                             /* effects */
enum { FAR_MISSILE = 27, COLD_MISSILE = 28, MISSILE = 29, COLD_BURST = 124 };   /* pieces */
#define FLAMES       0x8C0DE8D4u                    /* uint32_t[4]: pieces, by how far it is charged: what is behind one, */
#define HEADS        0x8C0DE8E0u                    /* and from the second on what is at its head */
#define LEAVES_SMOKE 0x8C0E540Cu                    /* uint8_t */

#define IS_MISSILE   0x8C085680u                    /* methods */
#define HOLDS        0x8C085A20u
#define IS_COLD      0x8C085B80u
#define IS_FAR       0x8C085F40u

/* ---- how one flies ------------------------------------------------------------------------------------------------------- */

/* Its speed nears where it points, up and down faster than to the sides. Returns whether it is still above the ground. */
static int fly(kr_ctx *c, struct shot *s, float fast) {
    const float *ahead = &s->is.at.m[8];
    s->flies.x += within((ahead[0] * fast - s->flies.x) * 0.0625f, 0.0625f);
    s->flies.y += (ahead[1] * fast - s->flies.y) * 0.125f;
    s->flies.z += within((ahead[2] * fast - s->flies.z) * 0.0625f, 0.0625f);
    s->is.place.x += s->flies.x;
    s->is.place.y += s->flies.y;
    s->is.place.z += s->flies.z;
    return !(s->is.place.y > swd_height_at(c, s->is.place.x, s->is.place.z));
}

/* It turns to its target, but not into the ground that it will be over in 16 ticks. */
static void steer(kr_ctx *c, struct shot *s, float most, float roll) {
    const struct object *target = VIEW(struct object, s->target);
    const vector *at = &s->is.place;
    vector to = {target->place.x - at->x, target->place.y - at->y, 0.0f};
    if (target->bounds) to.y += *VIEW(float, target->bounds + 8u) * 0.5f;
    to.z = target->place.z - at->z;
    float down = swd_height_at(c, s->flies.x * 16.0f + at->x, s->flies.z * 16.0f + at->z) - 0.3125f - at->y;
    if (to.y > down) to.y = down;
    swd_turn_back(c, &s->is.at, &to, &to);
    float up = within((float)swd_angle(c, -to.y, to.z) * 0.0000152587890625f, most);
    swd_turn_a_little(c, &s->is.at, up, to.x > 0.0f ? 0.0625f : -0.0625f, roll);
}
static int every(const struct shot *s, uint32_t ticks) { return (*VIEW(uint32_t, FRAMES) - s->is.phase) % ticks == 0; }
static void arrive(struct shot *s) { *(vector *)(void *)&s->is.at.m[12] = s->is.place; }

/* ---- the simple one -------------------------------------------------------------------------------------------------------- */

/* 0x8C085680 */
static int32_t missile(kr_ctx *c, uint32_t shot, uint32_t message, uint32_t argument) {
    ENTER(0x8c085680u);
    if (message == TOUCHES) return swd_shot_ends(c, shot, argument ? VIEW(struct contact, argument) : NULL, BURST_IN_AIR, SOUND_BANG);
    if (message != TICK) return 0;
    struct shot *s = EDIT(struct shot, shot);
    if (!fly(c, s, 0.23283329606056213f)) {
        swd_play(c, *VIEW(uint32_t, SOUNDS), SOUND_BANG, 1, place_address(shot));
        swd_effect(c, own_place_address(shot), BURST);
        swd_destroy(c, shot, 1);
        return -1;
    }
    arrive(s);
    steer(c, s, 0.0625f, 0.0f);
    if (every(s, 32)) swd_straighten(c, &s->is.at);
    if (*VIEW(uint8_t, LEAVES_SMOKE) && !s->is.what && s->left % 4 == 0) {
        uint32_t puff = swd_effect(c, own_place_address(shot), SMOKE);
        EDIT(struct object, puff)->flags |= FACES_US_AS_IT_IS;
        EDIT(struct object, puff)->angles.z = (float)(s->left * 1536);
        swd_put_in_place(c, puff);
    }
    if (--s->left) return 0;
    swd_play(c, *VIEW(uint32_t, SOUNDS), SOUND_BANG, 1, place_address(shot));
    swd_effect(c, own_place_address(shot), BURST_IN_AIR);
    swd_delete_anywhere(c, shot);
    return -1;
}
PORT(8c085680) { c->r[0] = (uint32_t)missile(c, c->r[4], c->r[5], c->r[6]); }

/* ---- the one that makes its target cold ----------------------------------------------------------------------------------- */

/* 0x8C085A20: holds a vehicle for a while, which shakes and sinks. The vehicle is told of nothing meanwhile. */
static int32_t hold(kr_ctx *c, uint32_t object, uint32_t message) {
    ENTER(0x8c085a20u);
    uint32_t vehicle = VIEW(struct object, object)->others[0];
    if (message == TICK) {
        float *at = &EDIT(struct object, vehicle)->at.m[12];
        int32_t dice = swd_random(c);
        at[1] -= 0.01041666697710752f;
        at[0] += dice & 1 ? -0.0625f : 0.0625f;
        at[2] += dice & 2 ? -0.0625f : 0.0625f;
        return 0;
    }
    if (message != TIME_IS_UP) return 0;
    EDIT(struct object, vehicle)->flags &= ~(uint32_t)FROZEN;
    swd_is_told_now(c, vehicle);
    swd_delete(c, object);
    return -1;
}
PORT(8c085a20) { c->r[0] = (uint32_t)hold(c, c->r[4], c->r[5]); }

/* 0x8C085B00 */
static void burst_cold(kr_ctx *c, uint32_t shot, uint32_t place) {
    ENTER(0x8c085b00u);
    uint32_t burst = swd_make(c, VIEW(struct object, shot)->kit, COLD_BURST, sizeof(struct object), WITH_MOVEMENT);
    struct object *b = EDIT(struct object, burst);
    b->flags = GONE | MOVES;
    b->place = *VIEW(vector, place);
    b->method = A_LIGHT;
    swd_enter(c, burst);
    for (uint32_t part = b->child; part;) {
        EDIT(struct object, part)->flags = FACES_US | FACES_US_AS_IT_IS;
        part = VIEW(struct object, part)->sibling;
        if (part) SPEND(4);
    }
    swd_play(c, *VIEW(uint32_t, SOUNDS), SOUND_BANG, 1, own_place_address(burst));
}
PORT(8c085b00) { burst_cold(c, c->r[4], c->r[5]); }

/* 0x8C085B80 */
#define COLD_LIGHT 0x8802020u
static int32_t cold_hits(kr_ctx *c, uint32_t shot, uint32_t contact) {
    uint32_t other = VIEW(struct contact, contact)->other;
    int32_t result = 0;
    WITH_ROOM(place, sizeof(vector)) {
        *EDIT(vector, place) = VIEW(struct object, shot)->place;
        if (swd_shot_ends(c, shot, VIEW(struct contact, contact), 0, SOUND_BANG)) {
            burst_cold(c, shot, place);
            swd_flash(c, place, COLD_LIGHT);
            struct object *o = EDIT(struct object, other);
            if (o->kind != A_VEHICLE) {
                SPEND(44);
            } else if (o->flags & FROZEN) {
                SPEND(50);
            } else {
                uint32_t holder = swd_make_empty(c, sizeof(struct object));
                struct object *h = EDIT(struct object, holder);
                h->what = 0;
                o->flags |= FROZEN;
                h->others[0] = other;
                h->method = HOLDS;
                swd_is_told_now(c, holder);
                swd_set_timer(c, holder, 60);
                swd_is_not_told(c, other);
            }
            result = -1;
        }
    }
    return result;
}
static int32_t cold_missile(kr_ctx *c, uint32_t shot, uint32_t message, uint32_t argument) {
    ENTER(0x8c085b80u);
    if (message == TOUCHES) return cold_hits(c, shot, argument);
    if (message != TICK) return 0;
    struct shot *s = EDIT(struct shot, shot);
    if (!fly(c, s, 0.19790829718112946f)) {
        burst_cold(c, shot, own_place_address(shot));
        swd_destroy(c, shot, 1);
        return -1;
    }
    arrive(s);
    steer(c, s, 0.125f, 0.0625f);
    if (every(s, 16)) swd_straighten(c, &s->is.at);
    if (--s->left) return 0;
    burst_cold(c, shot, own_place_address(shot));
    swd_flash(c, own_place_address(shot), COLD_LIGHT);
    swd_delete_anywhere(c, shot);
    return -1;
}
PORT(8c085b80) { c->r[0] = (uint32_t)cold_missile(c, c->r[4], c->r[5], c->r[6]); }

static void strengthen(struct shot *s, uint32_t charge) {
    s->is.strength = strengths_of(CONCUSSION)->takes[charge];
    s->is.full_strength = strengths_of(CONCUSSION)->goes_in[charge];
}

/* 0x8C085F40: what carries it. It lets go of it where its movement ends. */
static int32_t far_missile(kr_ctx *c, uint32_t shot, uint32_t message, uint32_t argument) {
    ENTER(0x8c085f40u);
    const struct shot *s = VIEW(struct shot, shot);
    if (message == TICK) {
        float *at = &EDIT(struct object, shot)->at.m[12];
        at[0] += s->flies.x;
        at[1] += s->flies.y;
        at[2] += s->flies.z;
        return 0;
    }
    if (message != REACHED || swd_parent(c, argument) != shot) return 0;
    uint32_t cold = swd_make_shot(c, s->owner, shot, COLD_MISSILE, sizeof(struct shot), 0);
    uint32_t mark = swd_mark_on(c, shot, A_MUZZLE);
    struct shot *n = EDIT(struct shot, cold);
    n->is.flags = FROM_SPECIAL | HAS_OWNER | IS_TOLD | MOVES;
    n->is.method = IS_COLD;
    strengthen(n, 3);
    swd_enter_lists(c, cold);
    const float *ahead = &s->is.at.m[8];
    n->flies.x = ahead[0] * 0.23283329606056213f + s->flies.x;
    n->flies.y = (ahead[1] - 0.5f) * 0.23283329606056213f + s->flies.y;
    n->flies.z = ahead[2] * 0.23283329606056213f + s->flies.z;
    n->target = s->target;
    swd_piece_place(c, &n->is.place, shot, mark);
    swd_copy_blocks(c, &n->is.at, &s->is.at, 4);
    arrive(n);
    swd_delete_anywhere(c, shot);
    return -2;
}
PORT(8c085f40) { c->r[0] = (uint32_t)far_missile(c, c->r[4], c->r[5], c->r[6]); }

/* ---- the weapon -------------------------------------------------------------------------------------------------------------- */

/* 0x8C086100: `phase` is how far it was charged, full_strength how many missiles are still to come. */
static void aim_at_target(struct shot *s, uint32_t vehicle) {
    uint32_t target = VIEW(struct vehicle, vehicle)->target;
    s->target = target ? target : vehicle;
    s->left = 360;
}
static vector kick_of(const struct shot *s) {
    const float *ahead = &s->is.at.m[8];
    return (vector){-ahead[0] * 0.015625f, -ahead[1] * 0.015625f, -ahead[2] * 0.015625f};
}

static void fire_far_one(kr_ctx *c, uint32_t weapon, uint32_t vehicle) {
    uint32_t kit = VIEW(struct object, weapon)->kit;
    uint32_t shot = swd_make(c, kit, FAR_MISSILE, sizeof(struct shot), WITH_SMOOTH_MOVEMENT | WITH_MOVEMENT);
    uint32_t muzzle = kit ? swd_mark_on(c, weapon, A_MUZZLE) : 0;
    struct shot *s = EDIT(struct shot, shot);
    s->owner = vehicle;
    s->is.flags = HAS_OWNER;
    s->is.number = VIEW(struct object, vehicle)->number;
    s->is.kind = A_SHOT;
    if (muzzle) {
        swd_piece_in_world(c, &s->is.at, weapon, muzzle);
    } else {
        uint32_t there = swd_in_world(c, weapon);
        swd_copy_blocks(c, &s->is.at, VIEW(matrix, there), 4);
    }
    s->is.place = *PLACE_IN(&s->is.at);
    s->is.flags = HAS_OWNER | IS_TOLD | GONE | MOVES;
    s->is.method = IS_FAR;
    strengthen(s, 3);
    s->flies = VIEW(struct vehicle, vehicle)->speed;
    aim_at_target(s, vehicle);
    swd_enter_lists(c, shot);
    vector kick = kick_of(s);
    swd_push_in_world(c, vehicle, &kick, &s->is.place);
    swd_play(c, *VIEW(uint32_t, SOUNDS), SOUND_FAR_FIRED, 0, place_address(shot));
}

static void fire_one(kr_ctx *c, uint32_t weapon, uint32_t vehicle) {
    if (!vehicle) vehicle = swd_topmost(c, weapon);
    if (VIEW(struct object, vehicle)->kind != A_VEHICLE) return;
    struct object *w = EDIT(struct object, weapon);
    uint32_t charge = w->phase;
    uint32_t shot = swd_make_shot(c, vehicle, weapon, MISSILE, sizeof(struct shot), 0);
    uint32_t flame = swd_make(c, w->kit, *VIEW(uint16_t, FLAMES + 4u * charge), sizeof(struct object), WITH_MOVEMENT);
    EDIT(struct object, flame)->flags |= FACES_US | GONE | FACES_US_AS_IT_IS;
    swd_hang_on_piece(c, shot, swd_mark_on(c, shot, A_MUZZLE), flame);
    struct shot *s = EDIT(struct shot, shot);
    s->is.what = (uint8_t)charge;
    s->is.flags = HAS_OWNER | IS_TOLD | MOVES;
    s->is.method = IS_MISSILE;
    strengthen(s, charge);
    const float *ahead = &s->is.at.m[8], *aside = &s->is.at.m[0], *down = &s->is.at.m[4];
    const vector *speed = &VIEW(struct vehicle, vehicle)->speed;
    s->flies.x = ahead[0] * 0.11641664803028107f + speed->x;
    s->flies.y = (ahead[1] - 1.0f) * 0.11641664803028107f + speed->y;
    s->flies.z = ahead[2] * 0.11641664803028107f + speed->z;
    aim_at_target(s, vehicle);
    swd_enter_lists(c, shot);
    vector kick = kick_of(s);
    if (charge == 2) {                              /* the last one to one side, the second to the other, and the first up */
        uint32_t left = (uint16_t)w->full_strength;
        if (left == 1) {
            s->flies.x -= aside[0] * 0.13969998061656952f;
            s->flies.y -= aside[1] * 0.13969998061656952f;
            s->flies.z -= aside[2] * 0.13969998061656952f;
        } else if (left == 2 || left == 3) {
            const float *where = left == 2 ? aside : down;
            float sign = left == 2 ? 1.0f : -1.0f;
            s->flies.x += sign * where[0] * 0.13969998061656952f;
            s->flies.y += sign * where[1] * 0.13969998061656952f;
            s->flies.z += sign * where[2] * 0.13969998061656952f;
        }
    }
    if (--w->full_strength) swd_set_timer(c, weapon, charge == 2 ? 5 : 24);
    swd_push_in_world(c, vehicle, &kick, &s->is.place);
    swd_play(c, *VIEW(uint32_t, SOUNDS), SOUND_FIRED, 0, place_address(shot));
    if (!charge) return;
    uint32_t mark = swd_mark_on(c, shot, A_MUZZLE);
    swd_hang_on_piece(c, shot, mark, swd_make(c, w->kit, *VIEW(uint16_t, HEADS + 4u * charge), sizeof(struct object), WITH_MOVEMENT));
}

/* What the computer asks: how far it shall charge it. The nearer its target is, the further, if it has energy enough. */
static int32_t would_hit(kr_ctx *c, uint32_t vehicle) {
    const struct vehicle *v = VIEW(struct vehicle, vehicle);
    const int16_t *costs = strengths_of(CONCUSSION)->costs;
    float far = swd_distance(c, &v->is.place, &VIEW(struct object, v->target)->place);
    if (3.125f > far) return 0;
    if (v->energy > costs[3] * 3 && 6.25f > far) return 4;
    if (v->energy > costs[2] * 3 && 12.5f > far) return 3;
    if (v->energy > costs[1] * 3 && 25.0f > far) return 2;
    return 50.0f > far;
}

static int32_t weapon(kr_ctx *c, uint32_t object, uint32_t message, uint32_t argument) {
    ENTER(0x8c086100u);
    struct object *w = EDIT(struct object, object);
    switch (message) {
    case BEGIN:                                     /* missiles where it has places for them */
        for (uint32_t i = 0, rack = w->child, place; (place = swd_mark_on(c, rack, A_MUZZLE + i)) != 0; i++) {
            swd_hang_on_piece(c, rack, place, swd_make(c, w->kit, MISSILE, sizeof(struct object), 0));
            SPEND(19);
        }
        return 0;
    case FIRE:
        if (w->full_strength) return 0;
        if (swd_charge(argument) == 3) {
            fire_far_one(c, object, argument);
            return strengths_of(CONCUSSION)->rest;
        }
        w->phase = (uint8_t)swd_charge(argument);
        w->full_strength = (int16_t)(w->phase + 1);
        fire_one(c, object, argument);
        return strengths_of(CONCUSSION)->rest;
    case TIME_IS_UP:
        fire_one(c, object, argument);
        return strengths_of(CONCUSSION)->rest;
    case WOULD_HIT:
        return would_hit(c, argument);
    }
    return 0;
}
PORT(8c086100) { c->r[0] = (uint32_t)weapon(c, c->r[4], c->r[5], c->r[6]); }
