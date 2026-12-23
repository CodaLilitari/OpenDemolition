/* OpenDemolition's port: the Cloud Car. Its special is a bomb that flies in a curve so that it comes down on the target,
 * which freezes for a quarter of a second and then breaks out.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "camera.h"
#include "effects.h"
#include "modules.h"
#include "sound.h"
#include "terrain.h"

#include <math.h>

#define IS_CLOUD   0x8C0B3760u                      /* methods */
#define IS_BOMB    0x8C0B3860u
#define NO_TURN    0x8C0E8BECu                      /* matrix */
#define SPARKS_FLY 0x8C0DEEC8u                      /* vector */
enum { A_BOMB = 1, A_CLOUD = 2 };                   /* pieces and sounds of its kit */
enum { SOUND_DROPPED = 1, SOUND_FREEZES = 2 };
enum { SOUND_BOMB_ENDS = 62 };                      /* and of all */
enum { DROP_LIGHT = 132, ICE_SPARKS = 81 };         /* effects */
#define DROPS_FROM 0x8018u                          /* mark on the vehicle */
#define FAST       0.23283329606056213f             /* cells a tick */

/* ---- the bomb ------------------------------------------------------------------------------------------------------------------- */

/* 0x8C0B3760: what is left of one: it grows and shrinks again in half a second, and counts the ticks in its number. When it
 * begins, `argument` is what it comes from. */
static int32_t cloud(kr_ctx *c, uint32_t object, uint32_t message, uint32_t argument) {
    ENTER(0x8c0b3760u);
    FRAME(8);
    struct object *o = EDIT(struct object, object);
    if (message == TICK) {
        o->flags &= ~(uint32_t)UNSEEN;
        if (o->number++ > 31) {
            swd_delete_second(c, object);
            return -1;
        }
        float size = o->radius * kr_turn_sine((uint32_t)whole((float)(o->number << 10)) & 0xFFFFu);
        o->at.m[0] = o->at.m[5] = o->at.m[10] = o->at.m[15] = size;
    } else if (message == BEGIN) {
        *swd_at(object) = *PLACE_IN(&VIEW(struct object, argument)->at);
        o->radius *= 4.0f;
        if (o->model) *EDIT(float, MODEL_RADIUS(o->model)) *= 4.0f;
        o->flags |= UNSEEN | FACES_US;
        swd_is_told_now(c, object);
        o->number = 0;
    }
    return 0;
}
PORT(8c0b3760) { c->r[0] = (uint32_t)cloud(c, c->r[4], c->r[5], c->r[6]); }

static uint32_t make_cloud(kr_ctx *c, uint32_t bomb) {
    uint32_t left = swd_make_with_method(c, IS_CLOUD, VIEW(struct object, bomb)->kit, A_CLOUD, WITH_MOVEMENT | IN_PLACE);
    struct object *o = EDIT(struct object, left);
    if (o->movement) o->flags |= MOVES;
    swd_enter_second(c, left);
    swd_send(c, left, BEGIN, bomb);
    return left;
}

static int32_t fall(kr_ctx *c, uint32_t bomb) {
    struct shot *s = EDIT(struct shot, bomb);
    float *at = &s->is.at.m[12];
    at[0] += s->flies.x;
    at[1] += s->flies.y;
    at[2] += s->flies.z;
    s->flies.y += 0.0008544921875f;
    swd_turn_a_little(c, &s->is.at, -0.03125f, 0.0f, 0.0f);
    if (!(s->left & 31)) swd_straighten(c, &s->is.at);
    if (--s->left && !(at[1] > swd_height_at(c, at[0], at[2]))) {
        SPEND(78);
        return 0;
    }
    make_cloud(c, bomb);
    swd_play(c, *VIEW(uint32_t, SOUNDS), SOUND_BOMB_ENDS, A_LITTLE_OFF, place_address(bomb));
    if (s->left) swd_destroy(c, bomb, 1);
    else swd_delete_anywhere(c, bomb);
    return -1;
}

static int32_t hit(kr_ctx *c, uint32_t bomb, uint32_t contact) {
    if (!swd_shot_hits(c, bomb, VIEW(struct contact, contact), 0, SOUND_BOMB_ENDS)) return 0;
    uint32_t other = VIEW(struct contact, contact)->other, left = make_cloud(c, bomb);
    const struct shot *s = VIEW(struct shot, bomb);
    const struct object *o = VIEW(struct object, other);
    if (o->kind == A_VEHICLE && !(o->flags & (FROZEN | HAS_BURST))) {
        uint32_t ice = swd_freeze(c, other, (uint16_t)VIEW(struct vehicle, s->owner)->special_strength);
        if (ice) {
            struct object *i = EDIT(struct object, ice);
            i->others[1] = s->owner;
            i->full_strength = 50;
            i->flags |= FROM_WEAPON | FROM_SPECIAL | HAS_OWNER;
            swd_set_timer(c, ice, 16);
            swd_play(c, VIEW(struct kit, s->is.kit)->sounds, SOUND_FREEZES, 0, place_address(other));
            swd_sparks(c, bomb + (uint32_t)offsetof(struct object, at), SPARKS_FLY, ICE_SPARKS, 32, 1);
            *swd_at(left) = *PLACE_IN(&o->at);
            EDIT(struct object, left)->radius = o->radius;
        }
    }
    swd_delete_anywhere(c, bomb);
    return -1;
}

/* 0x8C0B3860 */
static int32_t bomb(kr_ctx *c, uint32_t object, uint32_t message, uint32_t argument) {
    ENTER(0x8c0b3860u);
    FRAME(28);
    return message == TICK ? fall(c, object) : message == TOUCHES ? hit(c, object, argument) : 0;
}
PORT(8c0b3860) { c->r[0] = (uint32_t)bomb(c, c->r[4], c->r[5], c->r[6]); }

/* Around the vertical axis only, and only if the target is at least twice as far ahead as to a side. */
static void turn_to(kr_ctx *c, uint32_t bomb, uint32_t target) {
    if (!target || !(VIEW(struct object, target)->flags & CAN_BE_SEEN)) return;
    vector to, unit;
    uint32_t from = swd_in_world(c, bomb);
    swd_place_back(c, VIEW(matrix, from), PLACE_IN(&VIEW(struct object, target)->at), &to);
    if (!(to.z > fabsf(to.x) + fabsf(to.x))) return;
    matrix turn;
    swd_copy_blocks(c, &turn, VIEW(matrix, NO_TURN), 4);
    to.y = 0.0f;
    swd_direction(c, &to, &unit);
    turn.m[0] = turn.m[10] = unit.z;
    turn.m[8] = unit.x;
    turn.m[2] = -unit.x;
    swd_turn_own(c, &EDIT(struct object, bomb)->at, &turn);
}

static void drop(kr_ctx *c, uint32_t vehicle) {
    const struct vehicle *v = VIEW(struct vehicle, vehicle);
    uint32_t mark = swd_mark_on(c, vehicle, DROPS_FROM), target = v->target;
    uint32_t bomb = swd_make(c, v->is.kit, A_BOMB, sizeof(struct shot), WITH_MOVEMENT);
    struct shot *s = EDIT(struct shot, bomb);
    s->owner = vehicle;
    s->is.flags = FROM_SPECIAL | HAS_OWNER | STAYS | IS_TOLD | MOVES;
    s->is.number = v->is.number;
    s->is.kind = A_SHOT;
    s->is.strength = 0;                             /* It is the ice that hurts. */
    swd_piece_in_world(c, &s->is.at, vehicle, mark);
    turn_to(c, bomb, target);
    swd_light_on(c, vehicle, &VIEW(struct piece, mark)->place, DROP_LIGHT);
    s->is.method = IS_BOMB;
    swd_enter_lists(c, bomb);
    s->left = 180;
    s->flies = (vector){s->is.at.m[8] * FAST + v->speed.x, 0.0f, s->is.at.m[10] * FAST + v->speed.z};
    swd_play(c, VIEW(struct kit, s->is.kit)->sounds, SOUND_DROPPED, FOLLOWS, place_address(bomb));
    if (!target) return;
    /* How many ticks it flies until it is there. It is as high as the target then. */
    const vector *there = &VIEW(struct object, target)->place, *here = PLACE_IN(&s->is.at);
    vector to = {there->x - here->x, 0.0f, there->z - here->z}, unit;
    float fast = swd_direction(c, &s->flies, &unit);
    float ticks = (float)whole((to.z * unit.z + (to.x * unit.x + to.y * unit.y)) / fast);
    s->flies.y = (there->y - here->y) / ticks - 0.00042724609375f * ticks;
}

/* ---- the vehicle ----------------------------------------------------------------------------------------------------------------- */

/* 0x8C0B3160: how it drives */
static void drive(kr_ctx *c, uint32_t vehicle) {
    ENTER(0x8c0b3160u);
    FRAME(276);
    static const struct way_to_glide how = {.hover = 0.9375f, .from_middle = 2, .steep = -0.75f, .slows = 0.0625f,
                                            .lifts = 0.015625f, .nose = 1.0f / 1024.0f, .leans = 0.0078125f, .level = 1,
                                            .cycles = 166};
    swd_glide(c, vehicle, &how);
}
PORT(8c0b3160) { drive(c, c->r[4]); }

/* 0x8C0B3AE0 */
static int32_t cloud_car(kr_ctx *c, uint32_t vehicle, uint32_t message, uint32_t argument) {
    ENTER(0x8c0b3ae0u);
    FRAME(152);
    switch (message) {
    case MAKE:
        return (int32_t)swd_set_make(c, swd_make(c, vehicle, 0, WITHOUT_FEET, WITH_MOVEMENT), MAKE_OF(CLOUD_CAR));
    case BEGIN:
        swd_begin_vehicle(c, vehicle);
        swd_start_engine(c, vehicle);
        return 0;
    case HAS_CAMERA:
        EDIT(struct camera, argument)->away += 1.0f;
        return 0;
    case TICK: {
        uint32_t wishes = swd_live(c, vehicle, argument);
        drive(c, vehicle);
        if (argument) swd_engine_sounds(c, vehicle, wishes);
        else SPEND(22);
        return 0;
    }
    case SPECIAL:
        drop(c, vehicle);
        return 0;
    case WOULD_HIT: {
        vector to = swd_target_from(c, argument);
        return swd_is_ahead(&to, 3.75f, 8);
    }
    }
    return swd_usual_answer(c, vehicle, message, argument);
}
PORT(8c0b3ae0) { c->r[0] = (uint32_t)cloud_car(c, c->r[4], c->r[5], c->r[6]); }
