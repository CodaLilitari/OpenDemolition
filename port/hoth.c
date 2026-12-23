/* OpenDemolition's port: Hoth: the snow, the walkers, the probe droid, and the base with its cannon, guns and gate. In a cave
 * lives a Wampa.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "arenas.h"
#include "curves.h"
#include "effects.h"
#include "match.h"
#include "shots.h"
#include "sound.h"
#include "stations.h"
#include "terrain.h"
#include "things.h"

#include <math.h>
#include <stdlib.h>

/* ---- snow -------------------------------------------------------------------------------------------------------------------------- */

/* 0x8C092980: flakes in a cube before the camera, four wide. What leaves it on one side comes in again on the other. */
#define A_FLAKE  14u
enum { FLAKES = 64 };
static void fall(kr_ctx *c, uint32_t snow, uint32_t ticks) {
    const float *camera = VIEW(matrix, CAMERA)->m;
    vector *at = swd_at(snow);
    vector to = {camera[8] * 4.0f + camera[12], camera[9] * 4.0f + camera[13], camera[10] * 4.0f + camera[14]};
    vector by = {at->x - to.x, (float)(int32_t)ticks * 0.01164166443f + (at->y - to.y), at->z - to.z};
    *at = to;
    for (uint32_t flake = VIEW(struct object, snow)->child; flake;) {
        vector *f = swd_at(flake);
        f->x = swd_remainder(c, f->x + by.x + 6.0f, 4.0f) - 2.0f;
        f->y = swd_remainder(c, f->y + by.y + 6.0f, 4.0f) - 2.0f;
        f->z = swd_remainder(c, f->z + by.z + 6.0f, 4.0f) - 2.0f;
        flake = VIEW(struct object, flake)->sibling;
        if (flake) SPEND(39);
    }
}
static float somewhere(kr_ctx *c) {
    int32_t random = swd_random(c);
    return (float)(int16_t)(random + random) * 0.0001220703125f;
}
static int32_t snowfall(kr_ctx *c, uint32_t snow, uint32_t message, uint32_t argument) {
    ENTER(0x8c092980u);
    FRAME(52);
    if (message == TICK) {
        if (argument) fall(c, snow, argument);
        else SPEND(14);
    } else if (message == BEGIN) {
        EDIT(struct object, snow)->flags |= IS_TOLD | GONE;
        for (int i = 0; i < FLAKES; i++) {
            if (i) SPEND(51);
            uint32_t flake = swd_make(c, ITS_KIT, A_FLAKE, sizeof(struct object), 0);
            struct object *f = EDIT(struct object, flake);
            f->flags |= FACES_US | FACES_US_AS_IT_IS;
            f->place.x = somewhere(c);
            f->place.y = somewhere(c);
            f->place.z = somewhere(c);
            f->angles.z = (float)swd_random(c);
            swd_put_in_place(c, flake);
            swd_hang_last(c, snow, flake);
        }
    }
    return 0;
}
PORT(8c092980) { c->r[0] = (uint32_t)snowfall(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C092B60: the arena itself. Every four seconds it has the computer decide what its vehicles do. */
static int32_t hoth(kr_ctx *c, uint32_t arena, uint32_t message) {
    ENTER(0x8c092b60u);
    FRAME(8);
    if (message == BEGIN && MODE <= 5) {
        uint32_t snow = swd_make_empty(c, sizeof(struct object));
        EDIT(struct object, snow)->method = 0x8C092980u;
        swd_enter(c, snow);
    }
    swd_usual_arena(c, arena, message);
    return 0;
}
PORT(8c092b60) { c->r[0] = (uint32_t)hoth(c, c->r[4], c->r[5]); }

/* ---- walkers --------------------------------------------------------------------------------------------------------------------------- */

/* 0x8C092C20: the head with its guns */
struct head {
    struct object is;                               /* `what` it does; `phase`: ticks until it aims again */
    uint32_t target;
    float turns_x, turns_y;                         /* angles a tick */
    uint32_t unknown;
    int16_t waits, shots;                           /* ticks until the next shot, and how many there are still */
};
_Static_assert(sizeof(struct head) == 188, "a walker's head");
enum { LOOKS_OUT, SHOOTS, TURNS_BACK };
enum { LOWEST = -4096, HIGHEST = 0x1999, ASIDE = 0x2000 };
static void turn_head(kr_ctx *c, uint32_t head, struct head *h) {
    h->is.angles.x = swd_turned_within(h->is.angles.x + h->turns_x, LOWEST, HIGHEST);
    if (h->is.what == TURNS_BACK && 16.0f > fabsf(h->is.angles.x)) h->turns_x = 0.0f;
    h->is.angles.y = swd_turned_within(h->is.angles.y + h->turns_y, -ASIDE, ASIDE);
    if (h->is.what == TURNS_BACK && 16.0f > fabsf(h->is.angles.y)) h->turns_y = 0.0f;
    swd_turn_in_place(c, head);
}
static void aim_head(kr_ctx *c, struct head *h, const matrix *m) {
    const vector *target = &VIEW(struct object, h->target)->place, *ahead = (const vector *)(const void *)&m->m[8];
    vector to = {target->x - m->m[12], target->y - m->m[13], target->z - m->m[14]}, axis;
    swd_direction(c, &to, &to);
    swd_cross(c, &axis, ahead, &to);
    h->turns_y = swd_steered(h->turns_y, axis.y * 16384.0f, 16.0f, 64.0f);
    swd_turn_back(c, m, &axis, &axis);
    if (to.z * ahead->z + (to.x * ahead->x + to.y * ahead->y) > 0.7070000172f)
        h->turns_x = swd_steered(h->turns_x, axis.x * 16384.0f, 16.0f, 128.0f);
}
static void fire_head(kr_ctx *c, uint32_t head, struct head *h, const matrix *m) {
    uint32_t shot = swd_make(c, THE_KIT, 60, sizeof(struct shot), WITH_MOVEMENT);
    struct shot *s = EDIT(struct shot, shot);
    matrix muzzle;
    swd_matrix_of(c, &muzzle, swd_mark_on(c, head, A_MUZZLE));
    swd_combine(c, m, &muzzle, &s->is.at);
    s->owner = head;
    s->is.number = VIEW(struct object, swd_topmost(c, head))->number;
    s->is.kind = A_SHOT;
    s->is.what = 3;
    s->is.place = *PLACE_IN(&s->is.at);
    s->is.flags = STAYS | IS_TOLD | MOVES;
    s->is.strength = 50;
    s->is.method = GUN_SHOT;
    s->flies = (vector){s->is.at.m[8] * 0.75f, s->is.at.m[9] * 0.75f, s->is.at.m[10] * 0.75f};
    s->left = 90;
    swd_enter_lists(c, shot);
    swd_play(c, *VIEW(uint32_t, SOUNDS), 40, 10, own_place_address(shot));
    if (--h->shots) {
        h->waits = (int16_t)(swd_random(c) * 12 / 32768 + 15);
    } else {
        h->is.what = TURNS_BACK;
        swd_set_timer(c, head, (uint32_t)(swd_random(c) * 60 / 32768 + 60));
    }
}
static uint32_t in_sight(kr_ctx *c, const matrix *m) {          /* a vehicle ahead, and near enough */
    EACH_NODE(node, ALL, 39) {
        uint32_t thing = THING_AT(node);
        const struct object *o = VIEW(struct object, thing);
        if (o->kind != A_VEHICLE || !o->strength || !(o->flags & CAN_BE_SEEN)) continue;
        vector v;
        swd_place_back(c, m, &o->place, &v);
        if (!(v.z > 0.0f) || !(20.0f > v.z) || fabsf(v.x) > fabsf(v.z + v.z)) continue;
        SPEND(89);
        return thing;
    }
    return 0;
}
static int32_t gunner(kr_ctx *c, uint32_t head, uint32_t message) {
    ENTER(0x8c092c20u);
    FRAME(240);
    struct head *h = EDIT(struct head, head);
    matrix m;
    if (message == TICK) {
        if (h->is.what == SHOOTS) {
            swd_copy_blocks(c, &m, VIEW(matrix, swd_in_world(c, head)), 4);
            if (--h->is.phase == 255) {
                h->is.phase = 4;
                aim_head(c, h, &m);
            }
            turn_head(c, head, h);
            if (!--h->waits) fire_head(c, head, h, &m);
        } else if (h->is.what == TURNS_BACK) {
            h->turns_x = within((h->is.angles.x > 414.0f ? -16.0f : 16.0f) + h->turns_x, 32.0f);
            h->turns_y = within((h->is.angles.y > 0.0f ? -16.0f : 16.0f) + h->turns_y, 16.0f);
            turn_head(c, head, h);
        }
    } else if (message == TIME_IS_UP && h->is.what == LOOKS_OUT) {
        swd_copy_blocks(c, &m, VIEW(matrix, swd_in_world(c, head)), 4);
        uint32_t target = in_sight(c, &m);
        if (target) {
            h->is.what = SHOOTS;
            h->target = target;
            h->waits = 90;
            h->shots = 2;
            swd_is_told_now(c, head);
        } else {
            swd_set_timer(c, head, 7);
        }
    } else if (message == TIME_IS_UP && h->is.what == TURNS_BACK) {
        swd_is_not_told(c, head);
        h->is.what = LOOKS_OUT;
        swd_set_timer(c, head, 15);
    }
    return 0;
}
PORT(8c092c20) { c->r[0] = (uint32_t)gunner(c, c->r[4], c->r[5]); }

/* 0x8C093380: the walker. It goes along route 32 until somebody has shot it down: then it falls, and bursts. */
struct walker {
    struct object is;                               /* `what`: FALLS */
    uint32_t unknown;
    float rest;                                     /* of a step */
    float speed;                                    /* 0 to 1: steps a tick */
    uint32_t unknown_b4;
    float time;                                     /* of its movement */
    struct journey goes;
};
_Static_assert(offsetof(struct walker, goes) == 0xBC, "a walker");
enum { FALLS = 255 };
static void walk(kr_ctx *c, uint32_t walker, struct walker *w) {
    if (w->is.what == 0) w->speed = 1.0f > w->speed + 0.01666666753590107f ? w->speed + 0.01666666753590107f : 1.0f;
    w->time += w->speed;
    swd_move_on(c, walker, w->time);
    int32_t steps = whole(w->rest + w->speed);
    w->rest = w->rest + w->speed - (float)steps;
    for (; steps > 0; steps--) {
        swd_travel(c, &w->goes);
        if (steps > 1) SPEND(31);
    }
    vector ahead = {w->goes.x.by, 0.0f, w->goes.z.by}, up, *at = swd_at(walker);
    at->x = w->goes.x.at;
    at->z = w->goes.z.at;
    at->y = swd_height_at(c, at->x, at->z);
    swd_smooth_slope_at(c, &up, at->x, at->z);
    swd_direction(c, &ahead, &ahead);
    ahead = (vector){-ahead.x, -ahead.y, -ahead.z};
    swd_unit_of(c, &up, &up);
    swd_stand_facing(c, &w->is.at, &ahead, &up);
}
static void hurt_walker(kr_ctx *c, uint32_t walker, struct walker *w, int32_t by) {
    if (w->is.what == FALLS) {
        SPEND(70);
        return;
    }
    if ((uint16_t)w->is.strength > by) {
        w->is.strength = (int16_t)(w->is.strength - by);
        return;
    }
    uint32_t head = swd_part(c, walker, 1);
    EDIT(struct object, head)->flags &= ~(uint32_t)MOVES;
    swd_is_not_told(c, head);
    swd_no_timer(c, head);
    swd_is_not_told(c, walker);
    w->is.what = FALLS;
    swd_go_over_to(c, walker, 1, 30);
    swd_moves_now(c, walker);
    swd_play(c, *VIEW(uint32_t, SOUNDS), 14, 0, place_address(walker));
}
static void begin_walker(kr_ctx *c, uint32_t walker, struct walker *w) {
    w->is.flags = (w->is.flags | IS_TOLD | NOT_WITH_TREE) & ~(uint32_t)MOVES;
    swd_begin_movement(c, walker, 0);
    uint32_t first = swd_curve_of(c, 32);
    w->goes.curve = first;
    uint32_t nearest = swd_nearest_curve(c, first, &w->is.place, 23);
    w->speed = 1.0f;
    w->goes.curve = nearest;
    w->goes.so_far = 0;
    swd_next_stretch(c, nearest, &w->goes.x, &w->goes.so_far, &w->goes.left);
    vector *at = swd_at(walker);
    *at = VIEW(struct curve_end, VIEW(struct curve, first)->from)->place;       /* for one tick, wherever it goes then */
    w->is.place = *at;
    uint32_t head = swd_resize(c, swd_part(c, walker, 1), sizeof(struct head));
    struct object *h = EDIT(struct object, head);
    h->flags |= MOVES;
    h->method = 0x8C092C20u;
    h->phase = 1;
    swd_set_timer(c, head, 60);
}
static int32_t walker(kr_ctx *c, uint32_t walker, uint32_t message, uint32_t argument) {
    ENTER(0x8c093380u);
    FRAME(136);
    struct walker *w = message == HOW_LARGE ? NULL : EDIT(struct walker, walker);
    switch (message) {
    case TICK:
        walk(c, walker, w);
        break;
    case BEGIN:
        begin_walker(c, walker, w);
        break;
    case TIME_IS_UP:
        swd_leave_wreck(c, walker);
        break;
    case TOUCHES: {
        const struct object *other = VIEW(struct object, VIEW(struct contact, argument)->other);
        if (w->is.what == 0 && other->kind == A_VEHICLE) SPEND(56);
        else if (other->kind != A_SHOT) SPEND(61);
        else hurt_walker(c, walker, w, (uint16_t)other->strength);
        break;
    }
    case HURT:
        hurt_walker(c, walker, w, (int32_t)argument);
        break;
    case REACHED:                                   /* It lies there. */
        if (w->is.what == FALLS) {
            swd_set_timer(c, walker, 0);
            return -2;
        }
        SPEND(11);
        break;
    case HOW_LARGE:
        return 264;
        break;
    case WRECKED:
        if (argument) swd_lay_roads(c, w->is.at.m[12], w->is.at.m[14], 2.0f);
        else SPEND(12);
        break;
    }
    return 0;
}
PORT(8c093380) { c->r[0] = (uint32_t)walker(c, c->r[4], c->r[5], c->r[6]); }

/* ---- stations ---------------------------------------------------------------------------------------------------------------------------- */

/* 0x8C093800: number 33 gives energy, 49 shield. */
enum { GIVES_ENERGY = 33, GIVES_SHIELD = 49, GIVES_NOTHING = 50 };
static int32_t generator(kr_ctx *c, uint32_t station, uint32_t message, uint32_t argument) {
    ENTER(0x8c093800u);
    FRAME(36);
    static const struct station_costs costs = {.same = 35, .burst = 20, .used = 20, .other = 26};
    int16_t number = message == HOW_LARGE ? 0 : VIEW(struct object, station)->number;
    if (message != BEGIN) return swd_usual_station(c, station, message, argument, number == GIVES_ENERGY, 1, costs);
    if (number != GIVES_NOTHING && swd_begin_station(c, station, number == GIVES_ENERGY)) {
        swd_hide_signs(c, station, number == GIVES_SHIELD ? 1 : 2, 1, 57);
        swd_look_full(c, station);
        return 0;
    }
    uint32_t part = VIEW(struct object, station)->child;
    if (!part) SPEND(26);
    while (part) {
        struct object *p = EDIT(struct object, part);
        if (p->number == 1 || p->number == 2) p->flags |= UNSEEN | GONE;
        else if (p->number) p->kind = A_WEAPON;
        part = p->sibling;
        if (part) SPEND(21);
    }
    return 0;
}
PORT(8c093800) { c->r[0] = (uint32_t)generator(c, c->r[4], c->r[5], c->r[6]); }

/* ---- the probe droid ------------------------------------------------------------------------------------------------------------------------ */

/* 0x8C094300: it hovers along route 33 and turns all the time. Who shoots it down gets a weapon. */
struct probe { struct object is; struct journey goes; uint32_t unknown[8]; };
_Static_assert(sizeof(struct probe) == 244, "a probe droid");
static int32_t probe_droid(kr_ctx *c, uint32_t probe, uint32_t message, uint32_t argument) {
    ENTER(0x8c094300u);
    FRAME(96);
    struct probe *p = message == HOW_LARGE ? NULL : EDIT(struct probe, probe);
    switch (message) {
    case TICK: {
        vector *at = swd_at(probe);
        swd_travel(c, &p->goes);
        at->x = p->goes.x.at;
        at->z = p->goes.z.at;
        at->y = swd_height_at(c, at->x, at->z) - 1.5625f;
        swd_spin(&p->is, 273.0f);
        break;
    }
    case BEGIN: {
        if (MODE == 4 || MODE == 10) {              /* These have droids enough. */
            swd_delete_with_shadow(c, probe);
            return -1;
        }
        p->is.flags |= IS_TOLD | NOT_WITH_TREE;
        uint32_t first = swd_curve_of(c, 33);
        p->goes.curve = first;
        p->goes.curve = swd_nearest_curve(c, first, &p->is.place, 22);
        p->goes.so_far = 0;
        swd_next_stretch(c, first, &p->goes.x, &p->goes.so_far, &p->goes.left);         /* and not the nearest */
        const vector *begins = &VIEW(struct curve_end, VIEW(struct curve, first)->from)->place;
        vector *at = swd_at(probe);
        at->x = begins->x;
        at->z = begins->z;
        p->is.place = *at;
        break;
    }
    case TOUCHES:
        swd_hurt_by_shot(c, VIEW(struct contact, argument));
        break;
    case HURT:
        swd_hurt(c, probe, argument);
        break;
    case HOW_LARGE:
        return sizeof(struct probe);
    case WRECKED: {
        if (argument) {
            SPEND(16);
            break;
        }
        uint32_t thing = swd_put_weapon(c, (uint32_t)(p->is.number - 28), PLACE_IN(&p->is.at));
        if (thing) *EDIT(uint8_t, thing + 0xB5u) = 2;                                   /* It jumps twice. */
        else SPEND(26);
        break;
    }
    }
    return 0;
}
PORT(8c094300) { c->r[0] = (uint32_t)probe_droid(c, c->r[4], c->r[5], c->r[6]); }

/* ---- the ion cannon --------------------------------------------------------------------------------------------------------------------------- */

/* 0x8C094600: where its shot has come down the ground moves up and down in a ring that becomes wider, and in the end lies as it
 * did before. */
enum { WAVE = 24 };                                 /* cells */
struct wave {
    struct object is;
    int32_t time;
    int16_t now[WAVE][WAVE], before[WAVE][WAVE];    /* how far down each cell is: x, z */
    uint8_t away[WAVE][WAVE];                       /* from the middle, in tenths of a cell */
};
_Static_assert(sizeof(struct wave) == 3052, "a wave of the ground");
static void move_ground(kr_ctx *c, struct wave *w) {
    int32_t x = whole(w->is.place.x) - WAVE / 2, z = whole(w->is.place.z) - WAVE / 2, reach = w->time / 2 + 48;
    for (int32_t i = 0; i < WAVE; i++) {
        if (i) SPEND(137);
        for (int32_t k = 0; k < WAVE; k++) {
            if (k) SPEND(123);
            int32_t near = 128 - w->away[i][k], high = near * 3 * near / 4, turn = (w->away[i][k] - reach) * 2048;
            int32_t down = 0;
            if (abs(turn) <= 0xFFFF)
                down = whole((float)high * kr_turn_sine((uint32_t)whole((float)turn) & 0xFFFFu) * 0.00390625f);
            w->now[i][k] = (int16_t)down;
            int32_t by = (int16_t)down - w->before[i][k];
            if (by) swd_raise(swd_cell_of(x + i, z + k), by);
        }
    }
    swd_copy_blocks(c, w->before, w->now, sizeof w->now / 16);
}
static void put_ground_back(kr_ctx *c, const struct wave *w) {
    int32_t x = whole(w->is.place.x) - WAVE / 2, z = whole(w->is.place.z) - WAVE / 2;
    for (int32_t i = 0; i < WAVE; i++) {
        if (i) SPEND(70);
        for (int32_t k = 0; k < WAVE; k++) {
            if (k) SPEND(57);
            if (w->before[i][k]) swd_raise(swd_cell_of(x + i, z + k), -w->before[i][k]);
        }
    }
}
static int32_t ground_wave(kr_ctx *c, uint32_t wave, uint32_t message, uint32_t argument) {
    ENTER(0x8c094600u);
    FRAME(52);
    struct wave *w = EDIT(struct wave, wave);
    if (message == TICK) {
        if (argument && w->time >= 0) move_ground(c, w);
        if (++w->time != 257) return 0;
        put_ground_back(c, w);
        swd_delete_anywhere(c, wave);
        return -1;
    } else if (message == BEGIN) {
        for (int32_t i = 0; i < WAVE; i++) {
            if (i) SPEND(35);
            for (int32_t k = 0; k < WAVE; k++) {
                if (k) SPEND(17);
                int32_t x = i - WAVE / 2, z = k - WAVE / 2;
                w->away[i][k] = (uint8_t)whole(swd_root(c, (float)((z * z + x * x) * 100)));
            }
        }
    } else if (message == TIME_IS_UP) {
        swd_is_told_now(c, wave);
    }
    return 0;
}
PORT(8c094600) { c->r[0] = (uint32_t)ground_wave(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C094920: a bolt, on its way up. `place` is how far in a tick. */
PORT(8c094920) {
    ENTER(0x8c094920u);
    FRAME(4);
    c->r[0] = (uint32_t)swd_flies_on(c, c->r[4], c->r[5], TIME_IS_UP);
}

/* 0x8C0949C0: what comes down for it: a piece of a ship, onto whom a player aims at. As long as that is more than a cell away it
 * drifts, but always to the same side. */
struct piece_of_ship {
    struct object is;
    vector speed;                                   /* This is as a vehicle has it. */
    float fast;
    vector spin;
    uint32_t unknown[5];
    uint32_t target;
};
_Static_assert(sizeof(struct piece_of_ship) == 220, "a piece of a ship");
static void come_down(kr_ctx *c, uint32_t object, struct piece_of_ship *p) {
    swd_drift(c, object);
    vector *at = swd_at(object);
    float ground = swd_height_at(c, at->x, at->z);
    if (ground > at->y) {
        const vector *to = &VIEW(struct object, p->target)->place;
        if (fabsf(to->x - at->x) > 1.0f) p->speed.x = within(p->speed.x + -0.0004340278101f, 0.3125f);
        if (fabsf(to->z - at->z) > 1.0f) p->speed.z = within(p->speed.z + -0.0004340278101f, 0.3125f);
        return;
    }
    uint32_t wave = swd_make_empty(c, sizeof(struct wave));
    struct object *w = EDIT(struct object, wave);
    at->y = ground;
    w->method = 0x8C094600u;
    w->place = *at;
    w->flags = GONE;
    swd_enter(c, wave);
    swd_set_timer(c, wave, 15);
    swd_play(c, *VIEW(uint32_t, SOUNDS), 62, 0, 0);
    swd_is_not_told(c, object);
    swd_leave_wreck(c, object);
    swd_quake(c, -341.33334350585938f, 17.066667556762695f);
    swd_lay_roads(c, at->x, at->z, 2.0f);
}
static int32_t falling_piece(kr_ctx *c, uint32_t object, uint32_t message, uint32_t argument) {
    ENTER(0x8c0949c0u);
    FRAME(44);
    if (message == TICK) come_down(c, object, EDIT(struct piece_of_ship, object));
    else if (message == TOUCHES) swd_hurt_by_shot(c, VIEW(struct contact, argument));
    else if (message == HURT) swd_hurt(c, object, argument);
    else if (message == WRECKED && argument) swd_delete_anywhere(c, object);
    return 0;
}
PORT(8c0949c0) { c->r[0] = (uint32_t)falling_piece(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C094C20: the cannon fires after every sixth of its strength that somebody shoots off: three bolts go up, there are three
 * bangs in the sky, and then something comes down. */
struct cannon {
    struct object is;                               /* `what` it does; `phase`: how many are left */
    uint32_t glow;                                  /* object: it becomes larger before the first bolt */
    int16_t left, each;                             /* strength until it fires */
    matrix glow_at;
    float size;
};
_Static_assert(sizeof(struct cannon) == 244, "a cannon");
enum { STANDS, GLOWS, FIRES, BANGS, HITS };
static void set_glow(kr_ctx *c, struct cannon *k) {
    vector by = {k->size, k->size, k->size};
    swd_stretched(c, &k->glow_at, &by, &EDIT(struct object, k->glow)->at);
}
static void send_bolt(kr_ctx *c, uint32_t cannon, struct cannon *k) {
    uint32_t bolt = swd_make(c, k->is.kit, 4, sizeof(struct object), WITH_MOVEMENT);
    if (bolt) {
        uint32_t muzzle = swd_mark_on(c, cannon, A_MUZZLE);
        struct object *b = EDIT(struct object, bolt);
        b->flags |= IS_TOLD | GONE | FACES_US | MOVES;
        b->kind = A_WEAPON;
        b->method = 0x8C094920u;
        swd_piece_in_world(c, &b->at, cannon, muzzle);
        b->place = (vector){b->at.m[8] * 0.9313331842f, b->at.m[9] * 0.9313331842f, b->at.m[10] * 0.9313331842f};
        swd_enter_lists(c, bolt);
        swd_play(c, SOUNDS_OF(cannon), 1, 0, 0);
        swd_set_timer(c, bolt, 180);
        swd_light_up(c, 0x20808080u);
    }
    if (--k->is.phase) {
        swd_set_timer(c, cannon, 18);
        return;
    }
    k->is.what = BANGS;
    swd_set_timer(c, cannon, 60);
    k->is.phase = 3;
    swd_take_off(c, k->glow);
    swd_delete_with_shadow(c, k->glow);
    k->glow = 0;
}
static void send_piece(kr_ctx *c, uint32_t cannon, struct cannon *k) {
    uint32_t object = swd_make(c, k->is.kit, swd_random(c) & 1 ? 17 : 18, sizeof(struct piece_of_ship), 0), player = 0;
    for (uint32_t i = 0; i < 4 && !player; i++) {
        player = *VIEW(uint32_t, PLAYERS + 4u * i);
        if (player) SPEND(40);
        else if (i < 3) SPEND(6);
    }
    if (player) {
        struct piece_of_ship *p = EDIT(struct piece_of_ship, object);
        uint32_t target = VIEW(struct vehicle, player)->target;
        p->target = target && VIEW(struct object, target)->kind == A_VEHICLE ? target : player;
        p->is.place = VIEW(struct object, p->target)->place;
        p->is.place.y -= 62.5f;
        p->is.strength = 100;
        p->is.phase = 1;
        p->is.flags |= IS_TOLD | NOT_WITH_TREE;
        p->is.method = 0x8C0949C0u;
        p->speed.y = 0.29296875f;
        p->spin.y = (float)(swd_random(c) & 511) * 0.000244140625f;
        swd_take_radius(c, object);
        swd_put_in_place(c, object);
        swd_enter_lists(c, object);
        swd_play(c, SOUNDS_OF(cannon), 3, 0, 0);
    }
    k->is.what = STANDS;
}
static void hurt_cannon(kr_ctx *c, uint32_t cannon, struct cannon *k, int32_t by) {
    if (by > 100) by = 100;
    if (k->is.what != STANDS) {
        k->is.strength = k->is.full_strength;
        return;
    }
    swd_hurt(c, cannon, (uint32_t)by);
    if (!k->is.strength) {
        SPEND(83);
        return;
    }
    k->left = (int16_t)(k->left - by);
    if (k->left > 0) {
        SPEND(92);
        return;
    }
    uint32_t glow = swd_make(c, k->is.kit, 4, sizeof(struct object), WITH_MOVEMENT);
    if (glow) {
        struct object *g = EDIT(struct object, glow);
        g->flags |= FACES_US | GONE;
        g->kind = A_WEAPON;
        swd_hang_on_piece(c, cannon, swd_mark_on(c, cannon, A_MUZZLE), glow);
        swd_begin_movement(c, glow, 0);
        swd_moves_now(c, glow);
        k->glow = glow;
        swd_copy_blocks(c, &k->glow_at, &g->at, 4);
        k->size = 0.3000000119f;
        set_glow(c, k);
    }
    k->is.what = GLOWS;
    k->is.phase = 3;
    k->left = k->each;
    swd_is_told_now(c, cannon);
    swd_set_timer(c, cannon, 60);
}
static int32_t ion_cannon(kr_ctx *c, uint32_t cannon, uint32_t message, uint32_t argument) {
    ENTER(0x8c094c20u);
    FRAME(68);
    struct cannon *k = message == HOW_LARGE ? NULL : EDIT(struct cannon, cannon);
    switch (message) {
    case TICK:
        if (k->is.what != GLOWS) break;
        k->size += 0.01166666672f;
        if (!(1.0f > k->size)) k->size = 1.0f;
        set_glow(c, k);
        break;
    case BEGIN:
        k->left = k->each = (int16_t)((uint16_t)k->is.full_strength / 6);
        break;
    case TIME_IS_UP:
        switch (k->is.what) {
        case GLOWS:
            k->is.what = FIRES;
            swd_is_not_told(c, cannon);
            send_bolt(c, cannon, k);
            break;
        case FIRES:
            send_bolt(c, cannon, k);
            break;
        case BANGS:
            swd_play(c, *VIEW(uint32_t, SOUNDS), 53, 1, 0);
            if (--k->is.phase) {
                swd_set_timer(c, cannon, 18);
            } else {
                k->is.what = HITS;
                swd_set_timer(c, cannon, 30);
                k->is.phase = 3;
            }
            break;
        case HITS:
            send_piece(c, cannon, k);
            break;
        default:
            SPEND(21);
        }
        break;
    case TOUCHES: {
        const struct object *other = VIEW(struct object, VIEW(struct contact, argument)->other);
        if (other->kind == A_SHOT) hurt_cannon(c, cannon, k, (uint16_t)other->strength);
        else SPEND(59);
        break;
    }
    case HURT:
        hurt_cannon(c, cannon, k, (int32_t)argument);
        break;
    case HOW_LARGE:
        return sizeof(struct cannon);
    case WRECKED:
        if (argument) {                             /* One can go where it stood. */
            uint32_t area = swd_area_numbered(c, 55);
            if (area) swd_set_ways(c, VIEW(struct area, AREA_AT(area)), OPEN_WAY);
            else SPEND(18);
        } else {
            swd_is_not_told(c, cannon);
        }
        break;
    }
    return 0;
}
PORT(8c094c20) { c->r[0] = (uint32_t)ion_cannon(c, c->r[4], c->r[5], c->r[6]); }

/* ---- gates ------------------------------------------------------------------------------------------------------------------------- */

static const struct passes UNDER_THE_SNOW = {
    .method = 0x8c093a60u, .flight = 180, .unseen = 181, .speed = 0.16298331f, .volume = 1.5f, .comes_out = 76
};
PORT(8c093a60) { c->r[0] = (uint32_t)swd_pass(c, &UNDER_THE_SNOW, c->r[4], c->r[5]); }

/* 0x8C093CE0: who drives into one of these three comes out of another. The last does not open from the outside. */
enum { LAST_GATE = 54, GATES = 3 };
enum { CLOSED, OPENS, OPEN, LETS_ONE_IN, CLOSES };              /* `what` */
static void move_gate(kr_ctx *c, uint32_t gate, uint32_t movement, uint32_t sound) {
    swd_begin_movement(c, gate, movement);
    swd_moves_now(c, gate);
    swd_play(c, SOUNDS_OF(gate), sound, 0, own_place_address(gate));
}
static void go_in(kr_ctx *c, uint32_t gate, struct object *g, uint32_t vehicle) {
    int32_t number = g->number + (swd_random(c) & 1) + 1;
    uint32_t passage = swd_make_empty(c, sizeof(struct passage));
    g->what = LETS_ONE_IN;
    if (number > LAST_GATE) number -= GATES;
    swd_sound_of_passage(c, vehicle);
    swd_take_in(c, passage, vehicle, UNDER_THE_SNOW.method);
    uint32_t exit = swd_numbered_in_tree(c, number), out = swd_way_out(c, exit, THE_WAY_OUT);
    if (out) {
        swd_comes_out_at(c, vehicle, exit, out);
        swd_goes_into(c, passage, &g->place, number + 460);
        if (VIEW(struct object, exit)->what == CLOSED) swd_set_timer(c, exit, 245);
    }
    swd_set_timer(c, passage, 64);
    if (g->number == LAST_GATE) swd_set_timer(c, gate, 120);
    swd_is_not_told(c, vehicle);
}
static void touch_gate(kr_ctx *c, uint32_t gate, struct object *g, const struct contact *t) {
    const struct object *other = VIEW(struct object, t->other);
    if (!swd_is_zone(t->bounds)) {
        if (other->kind != A_SHOT) SPEND(10);
        else if (other->number == LAST_GATE) SPEND(15);
        else swd_hurt(c, t->part, (uint16_t)other->strength);
        return;
    }
    if (other->kind != A_VEHICLE || t->other_part != t->other || other->flags & FROZEN) return;
    if (g->what == CLOSED) {
        if (g->number == LAST_GATE) {
            g->what = OPEN;
            return;
        }
        g->what = OPENS;
        swd_set_timer(c, gate, 30);
        move_gate(c, gate, 0, 0);
    } else if (g->what == OPEN) {
        float near = other->radius + 2.0f;
        if (!(near > fabsf(other->at.m[12] - g->at.m[12]))) SPEND(43);
        else if (!(near > fabsf(other->at.m[13] - g->at.m[13]))) SPEND(53);
        else if (!(near > fabsf(other->at.m[14] - g->at.m[14]))) SPEND(63);
        else go_in(c, gate, g, t->other);
    }
}
static int32_t gate(kr_ctx *c, uint32_t gate, uint32_t message, uint32_t argument) {
    ENTER(0x8c093ce0u);
    FRAME(240);
    struct object *g = EDIT(struct object, gate);
    switch (message) {
    case BEGIN:
        swd_hide_marks(c, gate, 11);
        swd_piece_place(c, &g->place, gate, swd_mark_on(c, gate, THE_WAY_IN));
        g->flags &= ~(uint32_t)MOVES;
        break;
    case TIME_IS_UP:
        switch (g->what) {
        case CLOSED:                               /* It has been told that somebody comes. */
            g->what = OPENS;
            swd_set_timer(c, gate, 30);
            if (g->number != LAST_GATE) move_gate(c, gate, 0, 0);
            break;
        case OPENS:
            g->what = OPEN;
            swd_set_timer(c, gate, 90);
            break;
        case OPEN:
        case LETS_ONE_IN:
            if (g->number == LAST_GATE) {
                g->what = CLOSED;
            } else {
                g->what = CLOSES;
                move_gate(c, gate, 1, 0);
            }
            break;
        }
        break;
    case TOUCHES:
        touch_gate(c, gate, g, VIEW(struct contact, argument));
        break;
    case REACHED:
        if (g->flags & MOVES && g->what >= OPENS && g->what <= CLOSES) {
            if (g->what == LETS_ONE_IN) swd_set_timer(c, gate, 30);
            else if (g->what == CLOSES) g->what = CLOSED;
            swd_moves_no_more(c, gate);
        }
        return swd_stays_there(c, argument);
    case HURT:
        swd_hurt(c, gate, argument);
        break;
    case WRECKED:
        if (g->flags & MOVES) swd_moves_no_more(c, gate);
        else SPEND(66);
        break;
    }
    return 0;
}
PORT(8c093ce0) { c->r[0] = (uint32_t)gate(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C095200: the gate of the base opens for five seconds. Who is under it when it comes down is hit and pushed aside. */
enum { IS_SHUT, STANDS_OPEN, COMES_DOWN };                      /* `what` */
static void touch_base_gate(kr_ctx *c, uint32_t gate, struct object *g, const struct contact *t) {
    const struct object *other = VIEW(struct object, t->other);
    if (swd_is_zone(t->bounds)) {
        if (other->kind != A_VEHICLE || other->flags & FROZEN || g->what != IS_SHUT) return;
        g->what = STANDS_OPEN;
        swd_set_timer(c, gate, 300);
        move_gate(c, gate, 0, 4);
        return;
    }
    if (other->kind == A_VEHICLE && VIEW(struct bounds, t->bounds)->kind == BOX &&
        VIEW(struct object, t->part)->number == 1 && g->what == COMES_DOWN) {
        vector there;
        swd_place_back(c, &g->at, PLACE_IN(&other->at), &there);
        swd_hit_somewhere(c, t->other, other->number < 0 ? -50 : -200, 0);
        vector push = {g->at.m[8] * 0.25f, 0.0f, g->at.m[10] * 0.25f};
        if (0.0f > there.z) push.x = -push.x, push.z = -push.z;
        swd_push_in_world(c, t->other, &push, PLACE_IN(&other->at));
    } else if (other->kind != A_SHOT) {
        return;
    }
    swd_hurt(c, gate, (uint16_t)other->strength);
}
static int32_t base_gate(kr_ctx *c, uint32_t gate, uint32_t message, uint32_t argument) {
    ENTER(0x8c095200u);
    FRAME(120);
    struct object *g = EDIT(struct object, gate);
    switch (message) {
    case BEGIN:
        g->flags &= ~(uint32_t)MOVES;
        break;
    case TIME_IS_UP:
        if (g->what == STANDS_OPEN) {
            g->what = COMES_DOWN;
            move_gate(c, gate, 1, 4);
        } else if (g->what == IS_SHUT) {
            g->phase = 0;
        } else if (g->what == COMES_DOWN) {
            swd_moves_now(c, gate);
        }
        break;
    case TOUCHES:
        touch_base_gate(c, gate, g, VIEW(struct contact, argument));
        break;
    case REACHED:
        if (g->flags & MOVES && (g->what == STANDS_OPEN || g->what == COMES_DOWN)) {
            if (g->what == COMES_DOWN) g->what = IS_SHUT, g->phase = 0;
            swd_moves_no_more(c, gate);
        }
        return swd_stays_there(c, argument);
    case HURT:
        swd_hurt(c, gate, argument);
        break;
    case WRECKED:
        if (argument) {
            swd_moves_no_more(c, gate);
            swd_moves_smoothly(c, gate);
            g->what = IS_SHUT;
        } else {
            swd_no_timer(c, gate);
            if (g->flags & MOVES) swd_moves_no_more(c, gate);
            g->what = COMES_DOWN;
            g->phase = 0;
        }
        break;
    }
    return 0;
}
PORT(8c095200) { c->r[0] = (uint32_t)base_gate(c, c->r[4], c->r[5], c->r[6]); }

/* ---- guns of the base ------------------------------------------------------------------------------------------------------------- */

/* 0x8C095540: the barrel. It turns to the nearest walker, fires two shots, and rests for ten seconds or more. It keeps how fast it
 * turns where its place would be. */
enum { NO_WALKER, TURNS_TO_IT, FIRES_AT_IT };                   /* `what`; `phase`: ticks until the next shot */
enum { A_WALKER = 48 };                                         /* its number */
static const struct gun_fires BARREL = {.light = 68, .shot = 61, .strength = 7, .flags_of_light = -1, .down = 0.0078125f};
static void turn_barrel(kr_ctx *c, uint32_t barrel, struct object *b) {
    const vector *target = PLACE_IN(&VIEW(struct object, b->others[1])->at);
    const matrix *m = VIEW(matrix, swd_in_world(c, barrel));
    vector to = {target->x - m->m[12], 0.0f, target->z - m->m[14]}, ahead = {m->m[8], m->m[9], m->m[10]}, axis;
    swd_direction(c, &to, &to);
    swd_cross(c, &axis, &ahead, &to);
    float *turns = &b->place.y;
    *turns = swd_steered(*turns, axis.y * 16384.0f, 16.0f, 128.0f);
    b->angles.y = swd_turned(b->angles.y + *turns);
    swd_turn_back(c, m, &axis, &axis);
    swd_turn_in_place(c, barrel);
    if (b->what == TURNS_TO_IT) {
        if (0.0625f > swd_length(c, &axis)) {
            swd_set_timer(c, barrel, 30);
            b->phase = 1;
            b->what = FIRES_AT_IT;
        }
    } else if (--b->phase) {
        SPEND(26);
    } else {
        swd_fire_from(c, &BARREL, barrel, barrel, A_MUZZLE, m);
        b->phase = 16;
    }
}
static uint32_t nearest_walker(kr_ctx *c, const vector *from) {
    uint32_t nearest = 0;
    float least = 64.0f;
    EACH_NODE(node, ALL, 31) {
        const struct object *o = VIEW(struct object, THING_AT(node));
        if (o->number != A_WALKER) continue;
        float away = fabsf(o->at.m[12] - from->x) + fabsf(o->at.m[14] - from->z);
        if (least > away) nearest = THING_AT(node), least = away;
    }
    return nearest;
}
PORT(8c095540) {
    ENTER(0x8c095540u);
    FRAME(168);
    uint32_t barrel = c->r[4], message = c->r[5];
    struct object *b = EDIT(struct object, barrel);
    if (message == TICK) {
        if (b->what == NO_WALKER) SPEND(17);
        else if ((int8_t)b->what < 0) SPEND(20);
        else if (b->what > FIRES_AT_IT) SPEND(23);
        else turn_barrel(c, barrel, b);
    } else if (message == TIME_IS_UP && b->what == NO_WALKER) {
        vector place = *VIEW(vector, swd_place_in_world(c, barrel));
        uint32_t walker = nearest_walker(c, &place);
        if (walker) {
            b->what = TURNS_TO_IT;
            b->place = (vector){0.0f, 0.0f, 0.0f};
            b->others[1] = walker;
            swd_is_told_now(c, barrel);
            swd_set_timer(c, barrel, 600);
            *EDIT(vector, IN_FRAME(0)) = place;
            swd_set_volume(c, swd_play(c, *VIEW(uint32_t, SOUNDS), 45, 0, IN_FRAME(0)), 2.0f);
        } else {
            swd_set_timer(c, barrel, 120);
        }
    } else if (message == TIME_IS_UP) {
        if ((int8_t)b->what < 0) {
            SPEND(23);
        } else if (b->what > FIRES_AT_IT) {
            SPEND(25);
        } else {
            b->what = NO_WALKER;
            swd_is_not_told(c, barrel);
            swd_set_timer(c, barrel, (uint32_t)(swd_random(c) * 180 / 32768 + 600));
        }
    }
    c->r[0] = 0;
}

/* 0x8C095A40: what that stands on */
PORT(8c095a40) {
    ENTER(0x8c095a40u);
    FRAME(4);
    if (c->r[5] == BEGIN) swd_begin_gun(c, c->r[4], 0x8C095540u);
    else swd_usual_target(c, c->r[4], c->r[5], c->r[6]);
    c->r[0] = 0;
}

/* ---- the Wampa ----------------------------------------------------------------------------------------------------------------------- */

struct ball {                                       /* of ice */
    struct object is;
    vector speed;
    uint32_t unknown;
    int32_t bounces;                                /* so many are left */
};
struct wampa {
    struct object is;                               /* `what`: below */
    vector speed;
    uint32_t unknown;
    vector goal;
    uint32_t cave, ball, unknown_too;               /* objects */
    uint32_t area;                                  /* struct area: where somebody must be for it to throw */
};
_Static_assert(offsetof(struct ball, bounces) == 0xB8 && sizeof(struct ball) == 188, "a ball of ice");
_Static_assert(sizeof(struct wampa) == 212 && offsetof(struct wampa, area) == 0xD0, "the Wampa");

/* 0x8C095B20: the ball flies, and bounces off the ground a few times. */
static void fly_on(kr_ctx *c, uint32_t ball, struct ball *b, uint32_t ticks) {
    vector *place = &b->is.place;
    place->x += b->speed.x;
    place->y += b->speed.y;
    place->z += b->speed.z;
    b->is.angles.y = swd_turned(b->is.angles.y + 136.0f);
    b->is.angles.x = swd_turned(b->is.angles.x - 1092.0f);
    b->speed.y += 0.0024414062f;
    float ground = swd_height_at(c, place->x, place->z) - b->is.radius;
    if (!(place->y > ground)) {
        if (ticks) swd_put_in_place(c, ball);
        else SPEND(8);
        return;
    }
    place->y = ground;
    b->speed.y = 0.4375f * b->speed.y - b->speed.y;
    if (--b->bounces == -1) {
        *place = *PLACE_IN(&b->is.at);
        swd_no_turn(c, &b->is.at);
        *swd_at(ball) = *place;
        swd_leave_wreck(c, ball);
        return;
    }
    uint32_t splinters = swd_make(c, THE_KIT, 123, sizeof(struct object), WITH_MOVEMENT);
    struct object *s = EDIT(struct object, splinters);
    s->flags = IS_TOLD | GONE | FACES_US | MOVES;
    s->kind = A_WEAPON;
    s->method = A_LIGHT;
    swd_copy_blocks(c, &s->at, &b->is.at, 4);
    s->at.m[13] += b->is.radius;
    swd_enter_lists(c, splinters);
    swd_play(c, *VIEW(uint32_t, SOUNDS), 6, 0, place_address(splinters));
}
static int32_t ball(kr_ctx *c, uint32_t ball, uint32_t message, uint32_t argument) {
    ENTER(0x8c095b20u);
    FRAME(44);
    struct ball *b = EDIT(struct ball, ball);
    if (message == TICK) {
        fly_on(c, ball, b, argument);
    } else if (message == TOUCHES) {
        uint32_t other = VIEW(struct contact, argument)->other;
        if (VIEW(struct object, other)->kind != A_VEHICLE) {
            SPEND(32);
            return 0;
        }
        vector push = {within(b->speed.x * 10.0f, 0.0078125f), within(b->speed.y * 10.0f, 0.0078125f),
                       within(b->speed.z * 10.0f, 0.0078125f)};
        swd_push_in_world(c, other, &push, PLACE_IN(&b->is.at));
        if (b->is.flags & TOUCHES_SOMETHING) return 0;
        b->is.flags |= TOUCHES_SOMETHING;           /* It hurts only once. */
        swd_hit_somewhere(c, other, -250, 1);
    } else if (message == WRECKED) {
        if (argument) {
            swd_delete_anywhere(c, ball);
            return -1;
        }
        SPEND(12);
    }
    return 0;
}
PORT(8c095b20) { c->r[0] = (uint32_t)ball(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C095E20: it comes out of its cave, waits until somebody is near, throws a ball of ice, and goes back. */
enum { COMES, WAITS, TAKES_AIM, THROWS, TURNS, GOES_BACK };
static uint32_t in_area(kr_ctx *c, uint32_t area) {             /* the first vehicle there that can be seen */
    EACH_NODE(node, ALL, 53) {
        const struct object *o = VIEW(struct object, THING_AT(node));
        if (o->kind != A_VEHICLE || !o->strength || !(o->flags & CAN_BE_SEEN)) continue;
        const struct area *a = VIEW(struct area, area);
        int32_t x = whole(o->place.x) - a->x, z = whole(o->place.z) - a->z;
        if (x >= 0 && x < a->wide && z >= 0 && z < a->high) return THING_AT(node);
    }
    return 0;
}
static void walk_wampa(kr_ctx *c, uint32_t wampa, struct wampa *w) {
    if (w->is.what == TURNS) {
        swd_spin(&w->is, -273.0f);
        return;
    }
    if (w->is.what > TURNS && w->is.what != GOES_BACK) SPEND(4);
    if (w->is.what != COMES && w->is.what != GOES_BACK) return;
    vector *at = swd_at(wampa);
    at->x += w->speed.x;
    at->y += w->speed.y;
    at->z += w->speed.z;
    if (w->is.what != COMES) {
        SPEND(28);
    } else if (!(0.3125f > fabsf(at->x - w->goal.x))) {
        SPEND(38);
    } else if (!(0.3125f > fabsf(at->z - w->goal.z))) {
        SPEND(45);
    } else {
        w->is.what = WAITS;
        swd_go_over_to(c, wampa, 1, 16);
        swd_set_timer(c, wampa, 1);
        swd_is_not_told(c, wampa);
    }
}
static int32_t wampa_goes_on(kr_ctx *c, uint32_t wampa, struct wampa *w) {
    switch (w->is.what) {
    case WAITS:
        if (in_area(c, w->area)) {
            w->is.what = TAKES_AIM;
            swd_go_over_to(c, wampa, 2, 4);
            swd_set_timer(c, wampa, 50);
            return 0;
        }
        swd_set_timer(c, wampa, 30);
        break;
    case TAKES_AIM: {
        uint32_t ball = swd_make(c, w->is.kit, 11, sizeof(struct ball), WITH_MOVEMENT);
        uint32_t piece = IN_FRAME(0), hand = swd_find_mark(c, wampa, A_MUZZLE, piece);
        swd_hang_first_on_piece(c, hand, *VIEW(uint32_t, piece), ball);
        w->ball = ball;
        struct ball *b = EDIT(struct ball, ball);
        b->bounces = 5;
        b->speed = (vector){w->is.at.m[8] * 0.15625f, w->is.at.m[9] * 0.15625f, w->is.at.m[10] * 0.15625f};
        w->is.what = THROWS;
        swd_set_timer(c, wampa, 56);
        break;
    }
    case THROWS: {
        const matrix *there = VIEW(matrix, swd_in_world(c, w->ball));
        struct object *b = EDIT(struct object, w->ball);
        swd_take_off(c, w->ball);
        b->method = 0x8C095B20u;
        swd_copy_blocks(c, &b->at, there, 4);
        b->place = *PLACE_IN(there);
        b->flags |= IS_TOLD;
        swd_enter_lists(c, w->ball);
        swd_play(c, SOUNDS_OF(wampa), 6, 0, place_address(wampa));
        break;
    }
    case TURNS:
        w->is.what = GOES_BACK;
        w->speed = (vector){-w->speed.x, -w->speed.y, -w->speed.z};
        swd_set_timer(c, wampa, 420);
        break;
    case GOES_BACK:
        swd_set_timer(c, w->cave, 60);
        swd_delete_anywhere(c, wampa);
        return -1;
    }
    return sizeof(struct wampa);
}
static int32_t wampa(kr_ctx *c, uint32_t wampa, uint32_t message) {
    ENTER(0x8c095e20u);
    FRAME(32);
    if (message == HOW_LARGE) return sizeof(struct wampa);
    struct wampa *w = EDIT(struct wampa, wampa);
    if (message == TICK) {
        walk_wampa(c, wampa, w);
    } else if (message == TIME_IS_UP) {
        return wampa_goes_on(c, wampa, w);
    } else if (message == REACHED && w->is.what == THROWS) {
        swd_go_over_to(c, wampa, 0, 16);
        swd_is_told_now(c, wampa);
        w->is.what = TURNS;
        swd_set_timer(c, wampa, 120);
        return -2;
    } else if (message == REACHED) {
        SPEND(11);
    }
    return 0;
}
PORT(8c095e20) { c->r[0] = (uint32_t)wampa(c, c->r[4], c->r[5]); }

/* 0x8C096260: one like an example, which stands where it shall go to */
static uint32_t wampa_like(kr_ctx *c, uint32_t example) {
    ENTER(0x8c096260u);
    FRAME(12);
    const struct object *e = VIEW(struct object, example);
    uint32_t wampa = swd_make_with_method(c, 0x8C095E20u, e->kit, e->piece, WITH_MOVEMENT | WITH_SMOOTH_MOVEMENT);
    struct wampa *w = EDIT(struct wampa, wampa);
    w->is.method = 0x8C095E20u;
    w->is.kind = 4;
    w->is.flags = (e->flags & ~(uint32_t)(UNSEEN | GONE)) | IS_TOLD | MOVES;
    w->is.number = e->number;
    w->is.angles = e->angles;
    w->is.phase = e->phase;
    w->goal = e->place;
    return wampa;
}
PORT(8c096260) { c->r[0] = wampa_like(c, c->r[4]); }

/* 0x8C096300: the caves. There are three; only the first one is ever told that its time is up. */
enum { FIRST_CAVE = 1024, CAVES = 3 };
static uint32_t cave(kr_ctx *c, uint32_t cave, uint32_t message) {
    ENTER(0x8c096300u);
    FRAME(20);
    if (message == MAKE) {                          /* `cave` is a kit then. */
        uint32_t made = swd_make_empty(c, sizeof(struct object));
        EDIT(struct object, made)->kit = cave;
        return made;
    }
    if (message == BEGIN) {
        struct object *o = EDIT(struct object, cave);
        o->flags |= UNSEEN | GONE;
        if (o->number == FIRST_CAVE) swd_set_timer(c, cave, 5);
    } else if (message == TIME_IS_UP) {
        uint32_t example = swd_numbered(c, EXAMPLES, swd_random(c) * CAVES / 32768 + FIRST_CAVE, 0);
        const struct object *e = VIEW(struct object, example);
        uint32_t wampa = wampa_like(c, example);
        struct wampa *w = EDIT(struct wampa, wampa);
        w->cave = cave;
        swd_copy_blocks(c, &w->is.at, &e->at, 4);
        const float *ahead = &w->is.at.m[8];
        w->is.place.x = e->place.x - ahead[0] * 6.5625f;
        w->is.place.y = e->place.y - ahead[1] * 6.5625f + 3.125f;
        w->is.place.z = e->place.z - ahead[2] * 6.5625f;
        *swd_at(wampa) = w->is.place;
        w->speed = (vector){ahead[0] * 0.015625f, ahead[1] * 0.015625f - 0.0074404767f, ahead[2] * 0.015625f};
        w->area = AREA_AT(swd_area_numbered(c, w->is.number));
        swd_enter_lists(c, wampa);
    }
    return 0;
}
PORT(8c096300) { c->r[0] = cave(c, c->r[4], c->r[5]); }
