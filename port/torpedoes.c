/* OpenDemolition's port: Proton Torpedos. They fly straight on. Charged to the full the weapon has a beam instead, which
 * grows out of it part by part, sweeps with the vehicle, and becomes thin.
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

#include <stdlib.h>

enum { SOUND_FIRED = 46, SOUND_BEAM = 47, SOUND_BANG = 61 };
enum { SPARKS = 87, BURST = 91 };                                               /* effects */
enum { TORPEDO = 41, STRONG_TORPEDO = 45, BEAM_PART = 48, BEAM_TIP = 49, BEAM = 50 };           /* pieces */
#define GLOWS        0x8C0DE8ECu                    /* uint32_t[3][4]: pieces that hang on a torpedo, by how far it is charged */
#define SPEEDS       0x8C0DE91Cu                    /* float[4] */
#define KICK         0x8C0DE92Cu                    /* vector */

#define IS_BEAM_PART 0x8C086800u                    /* methods */
#define IS_BEAM      0x8C086A00u
#define IS_TORPEDO   0x8C086DC0u
#define BEAM_BEGINS  0x8001u                        /* mark on the weapon */

/* ---- a torpedo ------------------------------------------------------------------------------------------------------------- */

/* 0x8C086DC0: the two weaker ones spin: `angles` has the cosine and the sine of how far in a tick. */
static int32_t torpedo(kr_ctx *c, uint32_t shot, uint32_t message, uint32_t argument) {
    ENTER(0x8c086dc0u);
    if (message == TOUCHES) return swd_shot_ends(c, shot, argument ? VIEW(struct contact, argument) : NULL, BURST, SOUND_BANG);
    if (message != TICK) return 0;
    struct shot *s = EDIT(struct shot, shot);
    vector *place = &s->is.place;
    place->x += s->flies.x;
    place->y += s->flies.y;
    place->z += s->flies.z;
    *(vector *)(void *)&s->is.at.m[12] = *place;
    if (s->is.phase <= 1) {
        matrix turn;
        swd_no_turn(c, &turn);
        turn.m[0] = turn.m[5] = s->is.angles.x;
        turn.m[1] = s->is.angles.y;
        turn.m[4] = -s->is.angles.y;
        swd_turn_own(c, &s->is.at, &turn);
        if (s->left % 32 == 0) swd_straighten(c, &s->is.at);
    }
    if (--s->left == 0) {
        swd_delete_anywhere(c, shot);
        return -1;
    }
    if (swd_height_at(c, place->x, place->z) > place->y) return 0;
    swd_play(c, *VIEW(uint32_t, SOUNDS), SOUND_BANG, 1, place_address(shot));
    swd_effect(c, own_place_address(shot), BURST);
    swd_destroy(c, shot, 1);
    return -1;
}
PORT(8c086dc0) { c->r[0] = (uint32_t)torpedo(c, c->r[4], c->r[5], c->r[6]); }

/* ---- the beam ---------------------------------------------------------------------------------------------------------------- */

#define PARTS 8u
struct beam {
    struct object is;                               /* `what`: GROWS and so on */
    uint32_t owner;
    uint32_t parts[PARTS], tip, weapon;
    float width;
    uint32_t shown;                                 /* so many of its parts can be seen */
    vector step;                                    /* from one part to the next */
};
_Static_assert(sizeof(struct beam) == 232 && offsetof(struct beam, step) == 0xDC, "a beam");
enum { GROWS, SHINES, STANDS, THINS };

/* 0x8C086800: a part of it. It hurts what it touches, which takes strength from the beam, and every 32 ticks it throws
 * sparks and a vehicle up. Where something is touched is only known if its bounds are a box. If not, the game takes what
 * lies on its stack for the place; here that is the middle of the thing. */
static void part_touches(kr_ctx *c, uint32_t part, const struct contact *contact, uint32_t touch) {
    uint32_t other = contact->other;
    struct shot *p = EDIT(struct shot, part);
    struct object *o = EDIT(struct object, other);
    swd_find_touch_of_other(c, part, contact, touch);
    vector *place = &EDIT(struct touch, touch)->place;
    *place = (vector){place->x * 0.5f, place->y * 0.5f, place->z * 0.5f};
    swd_place(c, &o->at, place, place);
    if (o->kind != A_WEAPON) swd_send(c, p->target, SPECIAL, (uint16_t)p->is.strength);
    if (p->left++ % 32) return;
    uint32_t at = touch + (uint32_t)offsetof(struct touch, place);
    p->left = (int16_t)(swd_random(c) / 4096);
    swd_effect(c, at, SPARKS);
    if (o->kind != A_VEHICLE) return;
    matrix there;                                   /* The game works out a push from this and does not use it. */
    swd_copy_blocks(c, &there, VIEW(matrix, swd_in_world(c, part)), 4);
    if (o->number < 0) swd_rumble_once(c, ~o->number, 20);
    swd_flash(c, at, 0x8004080u);
    o->at.m[13] -= 0.15625f;
}
static int32_t beam_part(kr_ctx *c, uint32_t part, uint32_t message, uint32_t argument) {
    ENTER(0x8c086800u);
    WITH_ROOM(room, 208) {
        UNSET_ROOM(room, 208);
        if (message == TOUCHES) part_touches(c, part, VIEW(struct contact, argument), room + 4u);
        else if (message == HURT) swd_hurt(c, part, argument);
    }
    return 0;
}
PORT(8c086800) { c->r[0] = (uint32_t)beam_part(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C086A00: the beam. Its parts are objects of their own, because something can touch each. */
static void place_parts(kr_ctx *c, struct beam *b, uint32_t beam) {
    matrix there;
    vector next = b->step;
    swd_copy_blocks(c, &there, VIEW(matrix, swd_in_world(c, beam)), 4);
    swd_copy_blocks(c, &EDIT(struct object, b->parts[0])->at, &there, 4);
    for (uint32_t i = 1; i < PARTS; i++) {
        if (i > 1) SPEND(46);
        struct object *part = EDIT(struct object, b->parts[i]);
        swd_copy_blocks(c, &part->at, &there, 4);
        swd_place(c, &there, &next, (vector *)(void *)&part->at.m[12]);
        next.x += b->step.x;
        next.y += b->step.y;
        next.z += b->step.z;
        part->flags ^= GONE;                        /* It flickers. */
    }
}
static int32_t beam(kr_ctx *c, uint32_t object, uint32_t message, uint32_t argument) {
    ENTER(0x8c086a00u);
    struct beam *b = EDIT(struct beam, object);
    switch (message) {
    case TICK:
        place_parts(c, b, object);
        if (b->is.what == THINS) {
            b->width -= 0.03166666626930237f;
            vector by = {b->width, b->width, 1.0f};
            swd_stretch(c, &b->is.at, &by);
            for (uint32_t i = 0; i < PARTS; i++) {
                if (i) SPEND(12);
                swd_stretch(c, &EDIT(struct object, b->parts[i])->at, &by);
            }
        }
        struct vehicle *v = EDIT(struct vehicle, b->owner);                     /* It brakes whoever has it. */
        v->spin.x *= 0.5f;
        v->spin.y *= 0.5f;
        v->spin.z *= 0.5f;
        v->speed.x -= v->speed.x * 0.25f;
        v->speed.y -= v->speed.y * 0.25f;
        v->speed.z -= v->speed.z * 0.25f;
        return 0;
    case TIME_IS_UP:
        switch (b->is.what) {
        case GROWS: {
            uint32_t part = b->parts[b->shown];
            EDIT(struct object, part)->flags &= ~(uint32_t)UNSEEN;
            if (b->shown) {
                swd_take_off(c, b->tip);
                uint32_t end = swd_mark_on(c, part, A_MUZZLE);
                swd_hang_on_piece(c, part, end, b->tip);
            }
            if (++b->shown < PARTS) {
                swd_set_timer(c, object, 3);
            } else {
                swd_set_timer(c, object, 60);
                b->is.what = SHINES;
            }
            return 0;
        }
        case SHINES:
            b->is.what = STANDS;
            swd_set_timer(c, object, 5);
            b->shown = 0;
            return 0;
        case STANDS:
            b->is.what = THINS;
            swd_set_timer(c, object, 30);
            b->shown = 0;
            b->width = 1.0f;
            return 0;
        case THINS:
            swd_is_not_told(c, object);
            swd_delete_part(c, object);
            return 0;
        }
        SPEND(39);
        return 0;
    case SPECIAL: {                                 /* It has hit something. */
        uint32_t strength = (uint16_t)b->is.strength;
        b->is.strength = (int16_t)(strength - (strength > argument ? argument : strength));
        for (uint32_t i = 0; i < PARTS; i++) {
            if (i) SPEND(10);
            EDIT(struct object, b->parts[i])->strength = (int16_t)(((uint16_t)b->is.strength + 4u) >> 3);
        }
        return 0;
    }
    case END:
        for (uint32_t i = 0; i < PARTS; i++) {
            if (i) SPEND(13);
            swd_delete_anywhere(c, b->parts[i]);
            b->parts[i] = 0;
        }
        return 0;
    }
    return 0;
}
PORT(8c086a00) { c->r[0] = (uint32_t)beam(c, c->r[4], c->r[5], c->r[6]); }

/* ---- the weapon -------------------------------------------------------------------------------------------------------------------- */

static uint32_t belongs_to_beam(kr_ctx *c, uint32_t kit, uint32_t piece, uint32_t bytes, uint32_t flags, const struct object *owner) {
    uint32_t object = swd_make(c, kit, piece, bytes, WITH_MOVEMENT);
    if (!object) return 0;
    struct object *o = EDIT(struct object, object);
    o->flags = flags;
    o->number = owner->number;
    o->kind = A_SHOT;
    return object;
}

static void fire_beam(kr_ctx *c, uint32_t weapon, uint32_t vehicle) {
    const struct strengths *how = strengths_of(PROTON);
    const struct vehicle *v = VIEW(struct vehicle, vehicle);
    uint32_t kit = VIEW(struct object, weapon)->kit;
    uint32_t object = belongs_to_beam(c, kit, BEAM, sizeof(struct beam), FROM_SPECIAL | HAS_OWNER, &v->is);
    if (!object) {
        SPEND(70);
        return;
    }
    struct beam *b = EDIT(struct beam, object);
    b->owner = vehicle;
    b->is.method = IS_BEAM;
    b->is.strength = how->takes[3];
    swd_no_turn(c, &b->is.at);
    swd_hang_last(c, weapon, object);
    swd_moves_now(c, object);
    swd_is_told_now(c, object);
    swd_aim_shot(c, object, v->target, 0);
    uint32_t mark = swd_mark_on(c, weapon, BEAM_BEGINS);
    swd_turn(c, &b->is.at, &VIEW(struct piece, mark)->place, (vector *)(void *)&b->is.at.m[12]);
    matrix there;
    swd_copy_blocks(c, &there, VIEW(matrix, swd_in_world(c, object)), 4);
    int16_t goes_in = how->goes_in[3];
    vector next = {0.0f, 0.0f, 0.0f};
    for (uint32_t i = 0; i < PARTS; i++) {
        if (i) SPEND(172);
        uint32_t part = belongs_to_beam(c, kit, BEAM_PART, sizeof(struct shot), FROM_SPECIAL | HAS_OWNER | MOVES | UNSEEN, &v->is);
        if (!part) continue;
        struct shot *p = EDIT(struct shot, part);
        p->owner = vehicle;
        p->target = object;
        p->is.strength = 4;
        p->is.full_strength = goes_in;
        p->is.method = IS_BEAM_PART;
        swd_copy_blocks(c, &p->is.at, &there, 4);
        if (i) {
            swd_place(c, &there, &next, (vector *)(void *)&p->is.at.m[12]);
            next.x += b->step.x;
            next.y += b->step.y;
            next.z += b->step.z;
        } else {
            next = b->step = VIEW(struct piece, swd_mark_on(c, part, A_MUZZLE))->place;
        }
        if (i & 1) p->is.flags |= GONE;
        swd_enter_lists(c, part);
        b->parts[i] = part;
    }
    uint32_t tip = swd_make(c, kit, BEAM_TIP, sizeof(struct object), WITH_MOVEMENT);
    if (tip) {
        struct object *t = EDIT(struct object, tip);
        t->flags = HAS_OWNER;
        t->number = v->is.number;
        t->kind = A_WEAPON;
        swd_no_turn(c, &t->at);
        uint32_t end = swd_mark_on(c, b->parts[0], A_MUZZLE);
        swd_hang_on_piece(c, b->parts[0], end, tip);
        b->tip = tip;
    }
    swd_set_timer(c, object, 3);
    b->weapon = weapon;
    WITH_ROOM(place, sizeof(vector)) {
        *EDIT(vector, place) = *PLACE_IN(&there);
        swd_play(c, *VIEW(uint32_t, SOUNDS), SOUND_BEAM, 0, place);
    }
}

static void fire_torpedo(kr_ctx *c, uint32_t weapon, uint32_t vehicle, uint32_t charge) {
    const struct vehicle *v = VIEW(struct vehicle, vehicle);
    uint32_t kit = VIEW(struct object, weapon)->kit, glow[3];
    uint32_t shot = swd_make_shot(c, vehicle, weapon, charge > 1 ? STRONG_TORPEDO : TORPEDO, sizeof(struct shot), 0);
    for (uint32_t i = 0; i < 3; i++) {
        uint16_t piece = *VIEW(uint16_t, GLOWS + 16u * i + 4u * charge);
        glow[i] = piece ? swd_make(c, kit, piece, sizeof(struct object), WITH_MOVEMENT) : 0;
    }
    uint32_t mark = charge > 1 ? 0 : swd_mark_on(c, shot, A_MUZZLE);
    struct shot *s = EDIT(struct shot, shot);
    s->is.flags = HAS_OWNER | IS_TOLD | MOVES;
    s->is.strength = strengths_of(PROTON)->takes[charge];
    s->is.full_strength = strengths_of(PROTON)->goes_in[charge];
    s->is.method = IS_TORPEDO;
    s->is.phase = (uint8_t)charge;
    for (uint32_t i = 0; i < 3; i++) {
        if (!glow[i]) continue;
        EDIT(struct object, glow[i])->flags |= i ? GONE : FACES_US | GONE | FACES_US_AS_IT_IS;
        swd_hang_on_piece(c, shot, mark, glow[i]);
    }
    swd_aim_shot(c, shot, v->target, 0);
    swd_enter_lists(c, shot);
    float fast = *VIEW(float, SPEEDS + 4u * charge);
    const float *ahead = &s->is.at.m[8];
    s->flies = (vector){fast * ahead[0] + v->speed.x, fast * ahead[1] + v->speed.y, fast * ahead[2] + v->speed.z};
    if (charge <= 1) {
        uint32_t turn = charge ? 1092u : 546u;
        s->is.angles.x = kr_turn_sine(turn + 0x4000u);
        s->is.angles.y = kr_turn_sine(turn);
    }
    s->left = 240;
    uint32_t sounds = *VIEW(uint32_t, SOUNDS);
    if (charge == 0) {
        swd_play(c, sounds, SOUND_FIRED, 0, place_address(shot));
        return;
    }
    if (charge == 2) {
        s->is.sound = (uint8_t)swd_play(c, sounds, SOUND_FIRED, 0x140000u, place_address(shot));
        swd_set_pitch(c, s->is.sound, 1.1224600076675415f);
    }
    s->is.sound = (uint8_t)swd_play(c, sounds, SOUND_FIRED, 0, place_address(shot));
    swd_set_pitch(c, s->is.sound, 1.189210057258606f);
    swd_set_volume(c, s->is.sound, 2.0f);
}

/* What the computer asks: how far it shall charge it. The beam is only for a target that is slow. */
static int32_t would_hit(kr_ctx *c, uint32_t vehicle) {
    const struct vehicle *v = VIEW(struct vehicle, vehicle), *target = VIEW(struct vehicle, v->target);
    const int16_t *costs = strengths_of(PROTON)->costs;
    vector to;
    swd_place_back(c, &v->is.at, PLACE_IN(&target->is.at), &to);
    if ((float)(abs(whole(to.x)) * 6) > to.z) return 0;
    if (v->energy > costs[3] * 3 && 8.0f > to.z && 0.04656665772199631f > target->fast) return 4;
    if (v->energy > costs[2] * 3 && 16.0f > to.z) return 3;
    if (v->energy > costs[1] * 3 && 32.0f > to.z) return 2;
    return 32.0f > to.z;
}

/* 0x8C086F20 */
static int32_t weapon(kr_ctx *c, uint32_t object, uint32_t message, uint32_t argument) {
    ENTER(0x8c086f20u);
    if (message == WOULD_HIT) return would_hit(c, argument);
    if (message != FIRE) return 0;
    uint32_t charge = swd_charge(argument);
    if (charge == 3) fire_beam(c, object, argument);
    else fire_torpedo(c, object, argument, charge);
    swd_push(c, argument, VIEW(vector, KICK), PLACE_IN(&VIEW(struct object, object)->at));
    return strengths_of(PROTON)->rest;
}
PORT(8c086f20) { c->r[0] = (uint32_t)weapon(c, c->r[4], c->r[5], c->r[6]); }
