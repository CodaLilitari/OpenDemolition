/* OpenDemolition's port: the Swoop. Its special is the gunner behind the driver, who throws something round that jumps from
 * one vehicle to the next. Whom it hits loses a weapon, a helper or a power, or gets away with it.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "effects.h"
#include "match.h"
#include "modules.h"
#include "sound.h"
#include "terrain.h"

#define IS_BALL   0x8C0B5540u                       /* methods */
#define IS_GUNNER 0x8C0B5840u
#define CAN_BE_HIT 0x8C0791E0u                      /* damage.c */
enum { A_BALL = 1, A_SPARK = 2, A_BROKEN_BALL = 4 };                            /* pieces and sounds of its kit */
enum { SOUND_THROWN = 1, SOUND_HITS = 2, SOUND_ENDS = 3 };
enum { THROW_LIGHT = 72 };                          /* effect */
enum { THE_GUNNER = 0 };                            /* its part */

static uint32_t sounds_of(const struct object *o) { return VIEW(struct kit, o->kit)->sounds; }

/* ---- the ball ---------------------------------------------------------------------------------------------------------------------------- */

static int32_t team_of(int32_t player) { return *VIEW(int8_t, TEAMS + (uint32_t)~player); }

/* 0x8C0B5300: sends it to the nearest vehicle that can be seen, but not to the one it has just hit, whose number it has,
 * nor to anyone in the team of who threw it. Returns whether there is one. */
static int aim_at_next(kr_ctx *c, uint32_t ball) {
    ENTER(0x8c0b5300u);
    FRAME(52);
    struct shot *b = EDIT(struct shot, ball);
    int32_t thrower = VIEW(struct object, b->owner)->number, team = thrower >= 0 ? -1 : team_of(thrower);
    uint32_t nearest = 0;
    float least = 312.5f;
    EACH_NODE(node, ALL, 43) {
        uint32_t vehicle = THING_AT(node);
        const struct object *v = VIEW(struct object, vehicle);
        if (v->kind != A_VEHICLE || !(v->flags & CAN_BE_SEEN) || v->number == b->is.number) continue;
        if (v->number <= 0 && team == (uint8_t)team_of(v->number)) continue;
        float far = swd_distance(c, PLACE_IN(&v->at), PLACE_IN(&b->is.at));
        if (!(least > far)) continue;
        nearest = vehicle;
        least = far;
    }
    if (!nearest) return 0;
    vector to;
    swd_direction_to(c, &to, PLACE_IN(&b->is.at), &VIEW(struct object, nearest)->place);
    b->flies = (vector){to.x * 0.75f, to.y * 0.75f, to.z * 0.75f};
    return 1;
}
PORT(8c0b5300) { c->r[0] = (uint32_t)aim_at_next(c, c->r[4]); }

/* 0x8C0B5420: what is left of it falls down. */
static void break_ball(kr_ctx *c, uint32_t ball) {
    ENTER(0x8c0b5420u);
    FRAME(24);
    const struct shot *b = VIEW(struct shot, ball);
    uint32_t rest = swd_make(c, b->is.kit, A_BROKEN_BALL, sizeof(struct part), 0);
    struct part *p = EDIT(struct part, rest);
    swd_copy_blocks(c, &p->is.at, &b->is.at, 4);
    p->is.kind = 7;
    p->is.flags = IS_TOLD;
    p->is.method = SPINNING;
    p->flies = (vector){-b->flies.x * 0.0625f, -0.09313331544399261f, -b->flies.z * 0.0625f};
    swd_turn_somehow(c, p, 0.000244140625f);
    p->is.place = *PLACE_IN(&p->is.at);
    p->jumps = 2;
    swd_enter_lists(c, rest);
}
PORT(8c0b5420) { break_ball(c, c->r[4]); }

static void sparks(kr_ctx *c, uint32_t ball, uint32_t sound) {
    const struct object *b = VIEW(struct object, ball);
    swd_effect_of(c, place_address(ball), b->kit, A_SPARK);
    swd_set_volume(c, swd_play(c, sounds_of(b), sound, A_LITTLE_OFF, place_address(ball)), 2.0f);
}

static int32_t fly(kr_ctx *c, uint32_t ball) {
    struct shot *b = EDIT(struct shot, ball);
    float *at = &b->is.at.m[12];
    at[0] += b->flies.x;
    at[1] += b->flies.y;
    at[2] += b->flies.z;
    if (--b->left == 0) {
        swd_delete_anywhere(c, ball);
        return -1;
    }
    float ground = swd_height_at(c, at[0], at[2]);
    if (!(at[1] > ground)) {
        SPEND(70);
        return 0;
    }
    at[1] = ground;
    sparks(c, ball, SOUND_ENDS);
    if (aim_at_next(c, ball)) {
        SPEND(97);
        return 0;
    }
    break_ball(c, ball);
    swd_destroy(c, ball, 1);
    return -1;
}

/* `phase` counts how many it can still hit. Each time it loses a quarter of its strength. */
static int32_t hit(kr_ctx *c, uint32_t ball, uint32_t other) {
    struct shot *b = EDIT(struct shot, ball);
    const struct object *o = VIEW(struct object, other);
    if (o->kind == A_SHOT || o->kind == A_WEAPON) {
        SPEND(124);
        return 0;
    }
    b->is.number = o->number;
    int goes_on = aim_at_next(c, ball);
    uint32_t sound = SOUND_ENDS;
    if (o->kind == A_VEHICLE) {
        float much = goes_on ? 0.125f : 0.25f;
        vector push = {b->flies.x * much, b->flies.y * much, b->flies.z * much};
        swd_push_in_world(c, other, &push, PLACE_IN(&b->is.at));
        if (o->number < 0) swd_rumble_softly(c, ~o->number, 255, 4, 128);
        switch (swd_random(c) * 6 / 32768) {
        case 0: swd_drop_weapon(c, other); break;
        case 1: swd_drop_helper(c, other); break;
        case 2: swd_end_power(c, other); break;
        }
        if (--b->is.phase) sound = SOUND_HITS;
        else goes_on = 0;
        b->is.strength = (int16_t)(b->is.strength - ((uint16_t)b->is.strength >> 2));
    }
    sparks(c, ball, sound);
    if (goes_on) return -1;
    break_ball(c, ball);
    swd_delete_anywhere(c, ball);
    return -2;
}

/* 0x8C0B5540 */
static int32_t ball(kr_ctx *c, uint32_t object, uint32_t message, uint32_t argument) {
    ENTER(0x8c0b5540u);
    FRAME(44);
    return message == TICK ? fly(c, object) : message == TOUCHES ? hit(c, object, VIEW(struct contact, argument)->other) : 0;
}
PORT(8c0b5540) { c->r[0] = (uint32_t)ball(c, c->r[4], c->r[5], c->r[6]); }

/* ---- the gunner ---------------------------------------------------------------------------------------------------------------------------- */

/* `what` is his movement. He goes by the vehicle's `step`. */
enum { STANDS_UP = 1, AIMS = 3, SITS_DOWN = 5, SITS = 7 };

/* 0x8C0B5840 */
PORT(8c0b5840) {
    ENTER(0x8c0b5840u);
    FRAME(8);
    uint32_t gunner = c->r[4], message = c->r[5];
    struct object *g = EDIT(struct object, gunner);
    int32_t result = 0;
    if (message == REACHED && (g->what == STANDS_UP || g->what == SITS_DOWN)) {
        uint32_t vehicle = g->others[0];
        g->what = g->what == STANDS_UP ? AIMS : SITS;
        swd_begin_movement_at(c, gunner, g->what, 0);
        ON_TWO(vehicle)->step = 2.0f;
        result = -2;
    }
    c->r[0] = (uint32_t)result;
}

static void change(kr_ctx *c, uint32_t vehicle, uint8_t what) {
    struct on_two *t = ON_TWO(vehicle);
    EDIT(struct object, t->parts[THE_GUNNER])->what = what;
    swd_go_over_to_at(c, t->parts[THE_GUNNER], what, 0, 8);
    t->step = 0.0f;
}

/* While the special is being charged he stands up and turns to the target. Otherwise he sits and leans into the curves. */
static void move_gunner(kr_ctx *c, uint32_t vehicle, uint32_t first) {
    const struct vehicle *v = VIEW(struct vehicle, vehicle);
    struct on_two *t = ON_TWO(vehicle);
    uint32_t gunner = t->parts[THE_GUNNER];
    const struct object *g = VIEW(struct object, gunner);
    int up = v->special_charge > 128;
    if (g->what == (up ? STANDS_UP : SITS_DOWN)) {
        t->step += 0.5f;
    } else if (g->what != (up ? AIMS : SITS)) {
        change(c, vehicle, up ? STANDS_UP : SITS_DOWN);
    } else if (!up) {
        t->step += (v->steer * 6.0f + 1.0f + (v->steer * 6.0f + 1.0f) - t->step) * 0.125f;
    } else {
        float aside = 0.0f;
        if (v->target) {
            vector to;
            uint32_t from = swd_in_world(c, v->gun);
            swd_place_back(c, VIEW(matrix, from), &VIEW(struct object, v->target)->place, &to);
            int32_t angle = swd_angle(c, to.x, to.z);
            aside = (float)(angle < -0x4000 ? -0x4000 : angle > 0x3FFF ? 0x3FFF : angle);
        }
        t->step += ((aside + 16384.0f) * (1.0f / 8192.0f) - t->step) * 0.125f;
        /* It never goes back within a movement, only from its beginning. */
        if (first && whole(t->step) < (uint16_t)VIEW(struct player, VIEW(struct object, g->child)->movement)->from.time)
            swd_begin_movement_at(c, gunner, (uint32_t)(int32_t)(int8_t)g->what, 0);
    }
    if (first) swd_move_on(c, gunner, t->step);
}

/* ---- the vehicle --------------------------------------------------------------------------------------------------------------------------- */

static void throw(kr_ctx *c, uint32_t vehicle) {
    const struct vehicle *v = VIEW(struct vehicle, vehicle);
    uint32_t light = swd_make(c, *VIEW(uint32_t, KITS), THROW_LIGHT, sizeof(struct object), WITH_MOVEMENT);
    uint32_t hand = swd_part(c, ON_TWO(vehicle)->parts[THE_GUNNER], 1);
    uint32_t ball = swd_make_shot(c, vehicle, hand, A_BALL, sizeof(struct shot), light);
    swd_aim_shot(c, ball, v->target, 0);
    struct shot *b = EDIT(struct shot, ball);
    b->is.flags = FROM_WEAPON | FROM_SPECIAL | HAS_OWNER | IS_TOLD | MOVES;
    b->is.method = IS_BALL;
    b->is.strength = v->special_strength;
    b->is.full_strength = 50;
    b->left = 150;
    b->is.phase = 4;
    if (MODE == 6 || MODE == 3 || MODE == 9) b->is.strength = (int16_t)(b->is.strength * 2);
    const float *ahead = &b->is.at.m[8];
    b->flies = (vector){ahead[0] * 0.75f + v->speed.x, ahead[1] * 0.75f + v->speed.y, ahead[2] * 0.75f + v->speed.z};
    swd_enter_lists(c, ball);
    swd_set_timer(c, ball, 120);
    EDIT(struct object, light)->method = A_LIGHT;
    swd_moves_now(c, light);
    vector push = {-ahead[0] * 0.125f, -ahead[1] * 0.125f, -ahead[2] * 0.125f};
    swd_push_in_world(c, vehicle, &push, PLACE_IN(&b->is.at));
    swd_play(c, sounds_of(&b->is), SOUND_THROWN, 0, place_address(ball));
    if (v->is.number < 0) swd_rumble_softly(c, ~v->is.number, 255, 0, 64);
}

/* 0x8C0B58E0 */
static int32_t swoop(kr_ctx *c, uint32_t vehicle, uint32_t message, uint32_t argument) {
    ENTER(0x8c0b58e0u);
    FRAME(60);
    switch (message) {
    case MAKE: {
        uint32_t made = swd_make(c, vehicle, 0, BYTES_ON_TWO + 4u, WITH_SMOOTH_MOVEMENT);
        swd_make_on_two(c, made, MAKE_OF(SWOOP));
        ON_TWO(made)->parts[THE_GUNNER] = swd_part(c, made, 2);
        return (int32_t)made;
    }
    case BEGIN: {
        uint32_t gunner = ON_TWO(vehicle)->parts[THE_GUNNER], body = swd_part(c, gunner, 0);
        struct object *g = EDIT(struct object, gunner);
        EDIT(struct object, body)->method = CAN_BE_HIT;
        g->method = IS_GUNNER;
        g->others[0] = vehicle;
        g->flags |= MOVES;
        g->what = SITS;
        swd_begin_movement_at(c, gunner, SITS, 0);
        swd_begin_movement(c, body, 0);
        swd_moves_now(c, body);
        swd_begin_vehicle(c, vehicle);
        ON_TWO(vehicle)->step = 2.0f;
        swd_set_springs(vehicle, 64, 128);
        swd_start_engine(c, vehicle);
        return 0;
    }
    case TICK: {
        uint32_t wishes = swd_live(c, vehicle, argument);
        swd_drive_on_two(c, vehicle);
        move_gunner(c, vehicle, argument);
        if (argument) swd_engine_sounds(c, vehicle, wishes);
        return 0;
    }
    case SPECIAL:
        throw(c, vehicle);
        return 0;
    case WOULD_HIT: {
        vector to = swd_target_from(c, argument);
        return swd_is_ahead(&to, 20.0f, 3);
    }
    }
    return swd_usual_answer(c, vehicle, message, argument);
}
PORT(8c0b58e0) { c->r[0] = (uint32_t)swoop(c, c->r[4], c->r[5], c->r[6]); }
