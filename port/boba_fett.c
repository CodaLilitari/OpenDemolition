/* OpenDemolition's port: Boba Fett. His special is a rocket that steers to its target. Where it bursts, whoever is near is
 * lifted and burns for three seconds.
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

#define IS_FLAME     0x8C0B5FE0u                    /* methods */
#define IS_FIRE      0x8C0B6700u
#define IS_ROCKET    0x8C0B68E0u
#define NO_TURN      0x8C0E8BECu                    /* matrix */
#define LEAVES_SMOKE 0x8C0E540Cu                    /* uint8_t */
enum { A_FLAME = 1, FIRE_LIGHT = 2, A_FIRE = 3 };   /* pieces of his kit */
enum { SOUND_FIRED = 1, SOUND_BURNS = 2 };
enum { SMOKE = 37 };                                /* effect */
enum { A_SCRAP = 11 };                              /* what a piece of a vehicle is for */
enum { ENDS = 19 };                                 /* message from a flame to its fire */
#define FIRE_COLOUR 0x48000FFu

/* What is behind him: his legs hang below him and swing. */
struct behind {
    struct strut strut;
    uint32_t legs, body, rocket;                    /* objects */
    float swings[2], angles[2];                     /* around x and z: how far in a tick, and where they are */
};
_Static_assert(sizeof(struct behind) == 388 - 336, "what is behind Boba Fett");

static uint32_t sounds_of(const struct object *o) { return VIEW(struct kit, o->kit)->sounds; }

/* ---- the fire ---------------------------------------------------------------------------------------------------------------------------- */

struct flame {
    struct object is;                               /* others[0] is who burns, or 0, and others[1] the fire it hangs on. */
    uint32_t owner;
    matrix at;                                      /* where he is, without the shaking */
};
_Static_assert(sizeof(struct flame) == 236, "a flame");

/* Every eighth tick something small comes off. */
static void scrap(kr_ctx *c, uint32_t victim, const matrix *at) {
    const struct object *v = VIEW(struct object, victim);
    uint32_t which = swd_piece_for(c, v->kit, v->piece, A_SCRAP);
    if (!which) return;
    uint32_t piece = swd_make_alone(c, v->kit, VIEW(struct kit, v->kit)->pieces + 28u + 36u * which, sizeof(struct part));
    struct part *p = EDIT(struct part, piece);
    swd_turn_somehow(c, p, 0.000244140625f);
    p->is.kind = 7;
    p->is.flags |= NOT_WITH_TREE | IS_TOLD | (p->is.bounds ? 0 : GONE) | (p->is.movement ? MOVES : 0);
    p->is.number = v->number;
    p->is.method = SPINNING;
    vector *from = swd_at(piece);
    swd_copy_blocks(c, &p->is.at, VIEW(matrix, NO_TURN), 4);
    swd_somewhere_on(c, victim, from);
    p->flies = (vector){from->x * 0.03125f, from->y * 0.03125f, from->z * 0.03125f};
    swd_turn(c, at, &p->flies, &p->flies);
    p->flies.y = 0.0f;
    swd_place(c, at, from, from);
    swd_enter_lists(c, piece);
    p->jumps = swd_jumps_of(p->is.radius);
}

/* It reaches from the fire to its victim, who rises and shakes, and still lives if he has any strength. */
static void burn(kr_ctx *c, uint32_t flame, uint32_t first) {
    struct flame *f = EDIT(struct flame, flame);
    uint32_t victim = f->is.others[0];
    vector to, unit;
    swd_place_back(c, &VIEW(struct object, f->is.others[1])->at, PLACE_IN(&f->at), &to);
    float half = 0.5f * swd_direction(c, &to, &unit);
    swd_face(c, &f->is.at, &unit);
    for (int i = 8; i < 11; i++) f->is.at.m[i] *= half;
    if (VIEW(struct object, victim)->strength) swd_live(c, victim, first);
    int32_t dice = swd_random(c);
    f->at.m[13] -= 0.010416666977107525f;
    f->at.m[12] += dice & 1 ? -0.0416666679084301f : 0.0416666679084301f;
    f->at.m[14] += dice & 2 ? -0.0416666679084301f : 0.0416666679084301f;
    swd_turn_a_little(c, &f->at, (float)((dice & 511) - 256) * 0.000244140625f, 0.0f, 0.0f);
    if (!(f->is.phase++ & 7)) scrap(c, victim, &f->at);
    if (!first) return;
    matrix swell;
    swd_copy_blocks(c, &swell, VIEW(matrix, NO_TURN), 4);
    swell.m[0] = swell.m[10] = (float)swd_random(c) * 0.000030517578125f + 1.0f;
    swell.m[5] = (float)swd_random(c) * 0.000030517578125f + 1.0f;
    matrix *at = &EDIT(struct object, victim)->at;
    swd_copy_blocks(c, at, &f->at, 4);
    swd_turn_own(c, at, &swell);
}

static void begin_flame(kr_ctx *c, uint32_t flame, uint32_t victim) {
    struct flame *f = EDIT(struct flame, flame);
    uint32_t fire = f->is.others[1] = swd_parent(c, flame);
    if (victim) {
        struct object *v = EDIT(struct object, victim);
        f->owner = VIEW(struct object, fire)->others[0];
        v->flags |= FROZEN;
        f->is.others[0] = victim;
        swd_is_not_told(c, victim);
        swd_is_told_now(c, flame);
        swd_copy_blocks(c, &f->at, &v->at, 4);
        f->is.sound = (uint8_t)swd_play(c, sounds_of(&f->is), SOUND_BURNS, FOLLOWS, flame + (uint32_t)offsetof(struct flame, at) + 48u);
        swd_set_volume(c, f->is.sound, 2.0f);
        uint32_t light = swd_make(c, f->is.kit, FIRE_LIGHT, sizeof(struct object), WITH_MOVEMENT);
        struct object *l = EDIT(struct object, light);
        swd_copy_blocks(c, &l->at, VIEW(matrix, NO_TURN), 4);
        l->flags = FACES_US | FACES_US_AS_IT_IS;
        l->at.m[14] = 2.0f;
        swd_hang_first(c, flame, light);
        swd_hit_by(c, victim, f->owner, (uint16_t)VIEW(struct vehicle, f->owner)->special_strength, 50, 3, VIEW(vector, NOWHERE));
        if (v->number < 0) swd_rumble(c, ~v->number, 180, 255, 2, 128);
    } else {
        f->is.angles.y = (float)swd_random(c);
        f->is.angles.x = (float)swd_random(c);
        swd_turn_in_place(c, flame);
        for (int i = 8; i < 11; i++) f->is.at.m[i] += f->is.at.m[i];
    }
    swd_take_radius(c, flame);
    swd_moves_now(c, flame);
}

/* 0x8C0B5FE0: `argument` is who burns, when it begins: without anybody it is only to be seen. */
static int32_t flame(kr_ctx *c, uint32_t object, uint32_t message, uint32_t argument) {
    ENTER(0x8c0b5fe0u);
    FRAME(192);
    struct flame *f = EDIT(struct flame, object);
    switch (message) {
    case HOW_LARGE:
        return sizeof(struct flame);
    case BEGIN:
        begin_flame(c, object, argument);
        return 0;
    case TICK:
        burn(c, object, argument);
        return 0;
    case TIME_IS_UP: {
        uint32_t victim = f->is.others[0], fire = f->is.others[1];
        if (victim) {
            struct vehicle *v = EDIT(struct vehicle, victim);
            swd_is_told_now(c, victim);
            v->is.flags &= ~(uint32_t)FROZEN;
            v->speed = v->spin = (vector){0.0f, 0.0f, 0.0f};
            swd_stop_sound(c, f->is.sound);
        }
        swd_take_off(c, object);
        swd_send(c, fire, ENDS, object);
        swd_delete(c, object);
        return -1;
    }
    }
    return 0;
}
PORT(8c0b5fe0) { c->r[0] = (uint32_t)flame(c, c->r[4], c->r[5], c->r[6]); }

/* The nearest within eight cells that does not burn already, or 0 */
static uint32_t near_fire(kr_ctx *c, uint32_t fire) {
    const struct object *f = VIEW(struct object, fire);
    uint32_t nearest = 0;
    float least = 8.0f;
    EACH_NODE(node, ALL, 26) {
        uint32_t vehicle = THING_AT(node);
        const struct object *v = VIEW(struct object, vehicle);
        if (v->kind != A_VEHICLE || vehicle == f->others[0] || v->flags & FROZEN) continue;
        float far = swd_distance(c, PLACE_IN(&v->at), PLACE_IN(&f->at));
        if (!(least > far)) continue;
        nearest = vehicle;
        least = far;
    }
    return nearest;
}

/* 0x8C0B6700: where the rocket has burst. It has a new flame every eighth tick, 22 of them, and ends when only one is left:
 * if somebody burns in that, nobody lets him go any more. `argument` is the rocket, when it begins. */
static void fire(kr_ctx *c, uint32_t object, uint32_t message, uint32_t argument) {
    ENTER(0x8c0b6700u);
    FRAME(40);
    struct object *f = EDIT(struct object, object);
    if (message == BEGIN) {
        const struct shot *rocket = VIEW(struct shot, argument);
        f->radius = 16.0f;
        f->others[0] = rocket->owner;
        f->flags = GONE | FACES_US | MOVES;
        swd_copy_blocks(c, &f->at, VIEW(matrix, NO_TURN), 4);
        *swd_at(object) = *PLACE_IN(&rocket->is.at);
        swd_flash(c, place_address(object), FIRE_COLOUR);
        swd_set_timer(c, object, 0);
    } else if (message == TIME_IS_UP) {
        uint32_t victim = near_fire(c, object), next = swd_make_with_method(c, IS_FLAME, f->kit, A_FLAME, WITH_MOVEMENT);
        swd_hang_last(c, object, next);
        swd_send(c, next, BEGIN, victim);
        swd_set_timer(c, next, victim ? 180 : 32);
        if (++f->phase <= 21) swd_set_timer(c, object, 8);
    } else if (message == ENDS) {
        if (!f->child || !VIEW(struct object, f->child)->sibling) swd_delete_anywhere(c, object);
    }
}
PORT(8c0b6700) {
    fire(c, c->r[4], c->r[5], c->r[6]);
    c->r[0] = 0;
}

/* ---- the rocket -------------------------------------------------------------------------------------------------------------------------- */

/* It turns to its target, but not farther to a side than half a degree in a tick. */
static void steer(kr_ctx *c, struct shot *s) {
    const struct object *target = VIEW(struct object, s->target);
    const float *at = &s->is.at.m[12];
    vector to = {target->place.x - at[0], target->place.y - at[1], target->place.z - at[2]};
    if (target->bounds) to.y = *VIEW(float, target->bounds + 8u) * 0.5f + to.y;
    swd_turn_back(c, &s->is.at, &to, &to);
    float up = within((float)swd_angle(c, -to.y, to.z) * 0.0000152587890625f, 0.0625f);
    swd_turn_a_little(c, &s->is.at, up, to.x > 0.0f ? 0.0078125f : -0.0078125f, 0.0f);
    if (!((*VIEW(uint32_t, FRAMES) - s->is.phase) & 31)) swd_straighten(c, &s->is.at);
}

static int32_t burst(kr_ctx *c, uint32_t rocket) {
    uint32_t fire = swd_make_with_method(c, IS_FIRE, VIEW(struct object, rocket)->kit, A_FIRE, WITH_MOVEMENT);
    swd_send(c, fire, BEGIN, rocket);
    swd_enter_lists(c, fire);
    swd_delete_anywhere(c, rocket);
    return -1;
}

/* 0x8C0B68E0: `what` is 1. Without that it only gets faster until its time is up, when it leaves what it hangs on. */
static int32_t rocket(kr_ctx *c, uint32_t object, uint32_t message, uint32_t argument) {
    ENTER(0x8c0b68e0u);
    FRAME(64);
    (void)argument;
    struct shot *s = EDIT(struct shot, object);
    float *at = &s->is.at.m[12];
    const float *ahead = &s->is.at.m[8];
    if (message == TOUCHES) return burst(c, object);
    if (message == TIME_IS_UP) {
        const vector *speed = &VIEW(struct vehicle, s->owner)->speed;
        s->is.what = 1;
        swd_enter_lists(c, swd_let_go(c, object));
        s->flies = (vector){speed->x + ahead[0], speed->y + ahead[1], speed->z + ahead[2]};
        return 0;
    }
    if (message != TICK) return 0;
    at[0] += s->flies.x;
    at[1] += s->flies.y;
    at[2] += s->flies.z;
    float *flies = &s->flies.x;
    if (!s->is.what) {
        for (int i = 0; i < 3; i++) flies[i] += ahead[i] * 0.002328332979232073f;
    } else {
        for (int i = 0; i < 3; i++) flies[i] += within((ahead[i] * 0.23283329606056213f - flies[i]) * 0.0625f, 0.002328332979232073f);
        if (at[1] > swd_height_at(c, at[0], at[2]) || --s->left == 0) return burst(c, object);
        steer(c, s);
    }
    if (*VIEW(uint8_t, LEAVES_SMOKE) && !(s->left & 3)) {
        uint32_t puff = swd_effect(c, place_address(object), SMOKE);
        EDIT(struct object, puff)->flags |= FACES_US_AS_IT_IS;
        EDIT(struct object, puff)->angles.z = (float)(s->left * 2048);
        swd_put_in_place(c, puff);
    }
    return 0;
}
PORT(8c0b68e0) { c->r[0] = (uint32_t)rocket(c, c->r[4], c->r[5], c->r[6]); }

/* Another one like that on his back. Without a target it turns to himself. */
static int32_t shoot(kr_ctx *c, uint32_t vehicle) {
    const struct vehicle *v = VIEW(struct vehicle, vehicle);
    uint32_t on_back = VIEW(struct behind, BEHIND(vehicle))->rocket;
    uint32_t rocket = swd_make(c, v->is.kit, VIEW(struct object, on_back)->piece, sizeof(struct shot), WITH_MOVEMENT);
    struct shot *s = EDIT(struct shot, rocket);
    s->owner = vehicle;
    s->target = v->target ? v->target : vehicle;
    s->left = 240;
    s->is.flags = HAS_OWNER;
    s->is.number = v->is.number;
    s->is.method = IS_ROCKET;
    uint32_t from = swd_in_world(c, on_back);
    swd_copy_blocks(c, &s->is.at, VIEW(matrix, from), 4);
    swd_enter_lists(c, rocket);
    s->flies = v->speed;
    const float *ahead = &s->is.at.m[8];
    vector push = {-ahead[0] * 0.015625f, -ahead[1] * 0.015625f, -ahead[2] * 0.015625f};
    swd_push_in_world(c, vehicle, &push, PLACE_IN(&s->is.at));
    s->is.what = 1;
    swd_is_told_now(c, rocket);
    swd_play(c, sounds_of(&v->is), SOUND_FIRED, 0, swd_place_in_world(c, rocket));
    return 60;
}

/* ---- himself ------------------------------------------------------------------------------------------------------------------------------- */

/* His body stays upright, and his legs swing back when he gets faster. */
static void swing(kr_ctx *c, uint32_t vehicle) {
    const struct vehicle *v = VIEW(struct vehicle, vehicle);
    struct behind *b = EDIT(struct behind, BEHIND(vehicle));
    struct object *body = EDIT(struct object, b->body), *legs = EDIT(struct object, b->legs);
    body->angles.x += VIEW(matrix, swd_in_world(c, b->body))->m[9] * 1024.0f;
    swd_put_in_place(c, b->body);
    vector speed;
    swd_turn_back(c, &v->is.at, &v->speed, &speed);
    b->swings[0] += -speed.z * 1365.3333740234375f - b->angles[0] * 0.03125f - b->swings[0] * 0.03125f;
    b->swings[1] += speed.x * 1365.3333740234375f - b->angles[1] * 0.03125f - b->swings[1] * 0.03125f;
    if (abs(whole(legs->angles.x)) > 0x1C71) b->swings[0] -= 0.25f * b->swings[0];
    if (abs(whole(legs->angles.z)) > 0x1555) b->swings[1] -= 0.25f * b->swings[1];
    legs->angles.x = b->angles[0] += b->swings[0];
    legs->angles.z = b->angles[1] += b->swings[1];
    swd_put_in_place(c, b->legs);
}

/* 0x8C0B6CC0: how he flies */
static void drive(kr_ctx *c, uint32_t vehicle) {
    ENTER(0x8c0b6cc0u);
    FRAME(144);
    if (swd_hop(c, vehicle, &(struct way_to_hop){.levels = 0.015625f, .bows = 0.03125f, .lets_go = 1})) swing(c, vehicle);
}
PORT(8c0b6cc0) { drive(c, c->r[4]); }

/* 0x8C0B72C0 */
static int32_t boba_fett(kr_ctx *c, uint32_t vehicle, uint32_t message, uint32_t argument) {
    ENTER(0x8c0b72c0u);
    FRAME(32);
    switch (message) {
    case MAKE: {
        uint32_t made = swd_make(c, vehicle, 0, WITHOUT_FEET + sizeof(struct behind), WITH_MOVEMENT | WITH_SMOOTH_MOVEMENT);
        swd_set_make(c, made, MAKE_OF(BOBA_FETT));
        struct behind *b = EDIT(struct behind, BEHIND(made));
        b->legs = swd_part(c, made, 0);
        b->body = swd_part(c, made, 1);
        b->rocket = swd_part(c, made, 2);
        swd_make_strut(c, made, 512);
        return (int32_t)made;
    }
    case BEGIN:
        swd_begin_vehicle(c, vehicle);
        swd_start_engine(c, vehicle);
        return 0;
    case TICK: {
        uint32_t wishes = swd_live(c, vehicle, argument);
        drive(c, vehicle);
        if (argument) swd_engine_sounds(c, vehicle, wishes);
        else SPEND(13);
        return 0;
    }
    case SPECIAL:
        return shoot(c, vehicle);
    case WOULD_HIT: {
        const struct vehicle *by = VIEW(struct vehicle, argument);
        return 12.5f > swd_distance(c, &by->is.place, &VIEW(struct object, by->target)->place);
    }
    }
    return swd_usual_answer(c, vehicle, message, argument);
}
PORT(8c0b72c0) { c->r[0] = (uint32_t)boba_fett(c, c->r[4], c->r[5], c->r[6]); }
