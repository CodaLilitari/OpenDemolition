/* OpenDemolition's port: Dagobah: the swamp, in which what stands still sinks, with bats, a creature that swims along its route and jumps
 * at vehicles, roots that lead to other roots, and Yoda's dwelling, which sends shots back.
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
#include "terrain.h"
#include "things.h"

#include <math.h>
#include <stddef.h>

/* ---- the swamp --------------------------------------------------------------------------------------------------------------------------- */

#define SINKING 0x8C0ED2B4u                         /* struct list: what holds a vehicle, one for each that sinks */

/* 0x8C09E320: a ring on the water */
static uint32_t ring(kr_ctx *c, uint32_t kit, const vector *place, uint32_t piece) {
    ENTER(0x8c09e320u);
    FRAME(12);
    uint32_t object = swd_make(c, kit, piece, sizeof(struct object), WITH_MOVEMENT);
    struct object *o = EDIT(struct object, object);
    o->kind = 7;
    o->flags = GONE | FACES_US | MOVES;
    o->place = *place;
    o->method = A_SPLASH;
    for (uint32_t part = o->child; part;) {
        struct object *p = EDIT(struct object, part);
        p->flags = FACES_US;
        part = p->sibling;
        if (part) SPEND(4);
    }
    swd_show_second(c, object);
    return object;
}
PORT(8c09e320) { c->r[0] = ring(c, c->r[4], VIEW(vector, c->r[5]), c->r[6] & 0xFFFFu); }
static void lie_flat(kr_ctx *c, uint32_t ring) {                /* turned any way */
    struct object *r = EDIT(struct object, ring);
    r->angles.y = (float)swd_random(c);
    r->flags &= ~(uint32_t)FACES_US;
    swd_put_in_place(c, ring);
}

/* 0x8C09E3A0: a drop that flies up. `place` is how far in a tick. */
static int32_t drop(kr_ctx *c, uint32_t drop, uint32_t message, uint32_t ticks) {
    ENTER(0x8c09e3a0u);
    FRAME(44);
    struct object *d = EDIT(struct object, drop);
    if (message == TICK) {
        vector *at = swd_at(drop);
        d->place.y += 0.0024414062f;
        at->x += d->place.x;
        at->y += d->place.y;
        at->z += d->place.z;
        if (ticks) {
            vector ahead;
            swd_direction(c, &d->place, &ahead);
            swd_face(c, &d->at, &ahead);
        }
    } else if (message == TIME_IS_UP) {
        swd_delete_second(c, drop);
        return -1;
    }
    return 0;
}
PORT(8c09e3a0) { c->r[0] = (uint32_t)drop(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C09E460: what holds a vehicle in the swamp. It passes on what that is told of time, and has it lower meanwhile. */
struct swamp {
    struct object is;                               /* others[0]: the vehicle; place.y: how deep it is; phase: above 0 while it is
                                                     * on such ground; strength: how long it has been slow; full_strength: ticks until
                                                     * the next ring */
};
#define SLOW 0.058208324f                           /* cells a tick */
static void splash(kr_ctx *c, struct swamp *s, uint32_t vehicle) {
    const vector *at = PLACE_IN(&VIEW(struct object, vehicle)->at);
    if (!s->is.sound) s->is.sound = (uint8_t)swd_play(c, VIEW(struct kit, ITS_KIT)->sounds, 2, FOLLOWS, place_address(vehicle));
    swd_hit_somewhere(c, vehicle, -12, 0);
    swd_flash(c, place_address(vehicle), 0x20101010u);
    if (swd_random(c) & 1) return;
    uint32_t turn = (uint32_t)swd_random(c), object = swd_make(c, ITS_KIT, 13, sizeof(struct object), 0);
    float cosine = kr_turn_sine(turn + 0x4000u), sine = kr_turn_sine(turn);
    struct object *d = EDIT(struct object, object);
    d->kind = 7;
    d->flags = GONE;
    d->place = (vector){cosine * 1.25f + at->x, *VIEW(float, LIQUID) + 0.15625f, sine * 1.25f + at->z};
    d->method = 0x8C09E3A0u;
    swd_show_second(c, object);
    swd_is_told_now(c, object);
    d->place.x = -cosine * 0.0625f;
    d->place.y = (float)(swd_random(c) * 12 / 32768 + 24) * -0.0024414062f;
    d->place.z = -sine * 0.0625f;
    vector ahead;
    swd_direction(c, &d->place, &ahead);
    swd_face(c, &d->at, &ahead);
    swd_set_timer(c, object, 125);
}
static void struggle(kr_ctx *c, uint32_t vehicle) {
    const struct object *v = VIEW(struct object, vehicle);
    const vector *at = PLACE_IN(&v->at);
    vector place, push;
    place.x = (((float)swd_random(c) * 0.5f) * v->radius) * 3.0517578e-05f + at->x - v->radius * 0.25f;
    place.y = at->y;
    place.z = (((float)swd_random(c) * 0.5f) * v->radius) * 3.0517578e-05f + at->z - v->radius * 0.25f;
    push.x = (float)swd_random(c) * 1.9073486e-06f - 0.03125f;
    push.y = 0.0625f;
    push.z = (float)swd_random(c) * 1.9073486e-06f - 0.03125f;
    swd_push_in_world(c, vehicle, &push, &place);
}
static int32_t swamp(kr_ctx *c, uint32_t swamp, uint32_t message, uint32_t ticks) {
    ENTER(0x8c09e460u);
    FRAME(104);
    struct swamp *s = EDIT(struct swamp, swamp);
    uint32_t vehicle = s->is.others[0];
    if (message != TICK) return 0;
    if (s->is.what == 0) {
        s->is.what = 1;
        return 0;
    }
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    float *deep = &s->is.place.y;
    vector *at = swd_at(vehicle);
    if (v->is.flags & IS_TOLD) swd_is_not_told(c, vehicle);
    at->y -= *deep;
    v->speed.x -= v->speed.x * 0.03125f;
    v->speed.y -= v->speed.y * 0.03125f;
    v->speed.z -= v->speed.z * 0.03125f;
    swd_send(c, vehicle, TICK, ticks);
    at->y += *deep;
    if (SLOW > v->fast && s->is.phase) {
        s->is.phase--;
        if ((uint16_t)s->is.strength++ > 60) {      /* A second, and it sinks. */
            if (!s->is.full_strength) struggle(c, vehicle);
            s->is.strength = 60;
            *deep = *deep + 0.0026041667f > 0.625f ? 0.625f : *deep + 0.0026041667f;
        }
    } else {
        if (s->is.phase) s->is.phase--;
        if (s->is.strength) s->is.strength--;
        *deep -= 0.010416667f;
        if (0.0f > *deep) {                         /* It is out. */
            swd_remove(c, SINKING, swamp);
            swd_delete(c, swamp);
            swd_stop_sound(c, s->is.sound);
            if (!(v->is.flags & FROZEN)) swd_is_told_now(c, vehicle);
            return -1;
        }
    }
    if ((uint16_t)--s->is.full_strength != 0xFFFFu) return 0;
    if (s->is.sound) {
        float volume = 1.0f - (v->fast - SLOW) * 3.221189f;
        swd_set_volume(c, s->is.sound, 0.25f > volume ? 0.25f : volume > 1.0f ? 1.0f : volume);
    }
    if ((uint16_t)s->is.strength > 59) splash(c, s, vehicle);
    vector place = {at->x, *VIEW(float, LIQUID), at->z};
    lie_flat(c, ring(c, ITS_KIT, &place, 12));
    s->is.full_strength = (int16_t)(swd_random(c) * 12 / 32768 + 20);
    return 0;
}
PORT(8c09e460) { c->r[0] = (uint32_t)swamp(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C09E940: the arena itself */
static void is_in_swamp(kr_ctx *c, uint32_t vehicle) {
    const struct vehicle *v = VIEW(struct vehicle, vehicle);
    if (v->is.kind != A_VEHICLE) return;
    uint32_t node = swd_node_numbered(c, SINKING, v->is.number);
    if (!node && v->is.flags & IS_TOLD && SLOW > v->fast && !(*VIEW(float, LIQUID) - 0.9375f > v->is.at.m[13])) {
        uint32_t swamp = swd_make_empty(c, sizeof(struct swamp));
        struct swamp *s = EDIT(struct swamp, swamp);
        s->is.method = 0x8C09E460u;
        s->is.what = 0;
        s->is.number = v->is.number;
        swd_is_not_told(c, vehicle);
        s->is.others[0] = vehicle;
        swd_is_told_now(c, swamp);
        node = swd_add(c, SINKING, swamp);
    }
    if (node) EDIT(struct object, THING_AT(node))->phase = 2;
}
PORT(8c09e940) {
    ENTER(0x8c09e940u);
    FRAME(24);
    uint32_t arena = c->r[4], message = c->r[5], argument = c->r[6];
    if (message == MAKE) {
        swd_set_water(c, 4.21875f, 32767.0f);
    } else if (message == IS_DRAWN) {
        swd_draw_water(c);
    } else if (message == ON_SPECIAL_GROUND) {
        is_in_swamp(c, argument);
    } else {
        if (message == BEGIN) *EDIT(struct list, SINKING) = (struct list){SINKING + 4u, 0, SINKING};
        swd_usual_arena(c, arena, message);
    }
    c->r[0] = 0;
}

/* ---- roots -------------------------------------------------------------------------------------------------------------------------------- */

static const struct passes UNDER_THE_ROOTS = {
    .method = 0x8c09ed60u, .flight = 181, .unseen = 181, .speed = 0.13969998f, .volume = 1.5f, .comes_out = 61
};
PORT(8c09ed60) { c->r[0] = (uint32_t)swd_pass(c, &UNDER_THE_ROOTS, c->r[4], c->r[5]); }
PORT(8c09efe0) {
    ENTER(0x8c09efe0u);
    FRAME(228);
    swd_two_gates(c, c->r[4], c->r[5], c->r[6], &UNDER_THE_ROOTS, 97, 512, 1);
    c->r[0] = 0;
}

/* 0x8C09EB20: the stations: number 33 gives energy. Their lamps are a part of them. */
static int32_t station(kr_ctx *c, uint32_t station, uint32_t message, uint32_t argument) {
    ENTER(0x8c09eb20u);
    FRAME(32);
    static const struct station_costs costs = {.same = 36, .burst = 18, .used = 0, .other = 0};
    struct station *s = message == HOW_LARGE ? NULL : EDIT(struct station, station);
    uint32_t energy = s && s->is.number == 33;
    if (message == REACHED) {
        swd_show_left(c, s, s->is.others[0], costs.same);
        return 0;
    }
    if (message != BEGIN) return swd_usual_station(c, station, message, argument, energy, 1, costs);
    for (uint32_t part = s->is.child; part; part = VIEW(struct object, part)->sibling) {
        struct object *p = EDIT(struct object, part);
        if (p->number == 1) {
            SPEND(46);
            s->is.others[0] = part;
            p->kind = A_WEAPON;
            s->is.place = *VIEW(vector, swd_place_in_world(c, part));
            break;
        }
        if (p->sibling) SPEND(8);
    }
    swd_begin_station(c, station, energy);
    s->shown = 15;
    swd_begin_movement(c, s->is.others[0], 15);
    s->is.flags |= MOVES;
    return 0;
}
PORT(8c09eb20) { c->r[0] = (uint32_t)station(c, c->r[4], c->r[5], c->r[6]); }

/* ---- bats ---------------------------------------------------------------------------------------------------------------------------------- */

/* 0x8C09F3C0: one that hunts whoever has shot its hive down, and dips at him */
struct bat {
    struct object is;                               /* `what`: 1 when it leaves; place.y: how low it may fly */
    uint32_t target;
    vector flies;                                   /* cells a tick */
    float aside, climb, along;                      /* how unsteady it is, and by how much `flies` changes in a tick */
    int16_t left;                                   /* so often it still turns */
};
_Static_assert(offsetof(struct bat, left) == 0xC4, "a bat");
static void squeak(kr_ctx *c, uint32_t bat) { swd_play(c, SOUNDS_OF(bat), 0, 0, place_address(bat)); }
static void hunt(kr_ctx *c, uint32_t bat, struct bat *b) {
    const float *m = b->is.at.m;
    b->is.flags &= ~(uint32_t)GONE;
    vector to;
    swd_place_back(c, &b->is.at, &VIEW(struct object, b->target)->place, &to);
    swd_turn_a_little(c, &b->is.at, 0.0f, to.x > 0.0f ? 0.125f : -0.125f, 0.0f);
    swd_straighten(c, &b->is.at);
    b->aside += 0.00058208324f - (float)swd_random(c) * 3.5527542e-08f;
    b->along += 0.00058208324f - (float)swd_random(c) * 3.5527542e-08f;
    b->flies.x = m[8] * 0.12805831f - b->aside * m[0];
    b->flies.z = m[10] * 0.12805831f - b->along * m[2];
    swd_set_timer(c, bat, (uint32_t)(swd_random(c) * 7 / 32768 + 3));
    if (!(swd_random(c) & 63)) squeak(c, bat);
    int is_lower = m[13] > b->is.place.y;
    if (!(to.z > 0.0f)) {                          /* It has flown past. */
        if (is_lower) {
            b->is.phase = 0;
            swd_set_timer(c, bat, 7);
            b->climb = -0.000776111f;
        } else {
            b->flies.y = 0.0f;
        }
    } else if (!(3.75f > fabsf(to.x) + fabsf(to.z))) {
        b->is.phase = 0;
        b->climb = is_lower ? -0.000776111f : 0.0f;
    } else if (to.y > 0.0f) {
        b->climb = 0.006984999f;
        if (!b->is.phase) {
            b->is.phase = 1;
            squeak(c, bat);
        }
    }
}
static int32_t bat(kr_ctx *c, uint32_t bat, uint32_t message, uint32_t argument) {
    ENTER(0x8c09f3c0u);
    FRAME(244);
    struct bat *b = EDIT(struct bat, bat);
    if (message == TICK) {
        vector *at = swd_at(bat);
        at->x += b->flies.x;
        at->y += b->flies.y;
        at->z += b->flies.z;
        float up = b->flies.y + b->climb, water = *VIEW(float, LIQUID), ceiling = b->is.place.y;
        b->flies.y = -0.023283329f > up ? -0.023283329f : up > 0.12805831f ? 0.12805831f : up;
        float ground = swd_height_at(c, at->x, at->z);
        if (ground > water) ground = water;
        ground -= 0.15625f;
        at->y = ceiling > at->y ? ceiling : at->y > ground ? ground : at->y;
    } else if (message == TIME_IS_UP && b->is.what == 0) {
        if ((uint16_t)--b->left != 0xFFFFu) {
            hunt(c, bat, b);
        } else {
            swd_set_timer(c, bat, 600);
            b->climb = -0.0003880555f;
            b->is.place.y -= 31.25f;
            b->is.what = 1;
            squeak(c, bat);
        }
    } else if (message == TIME_IS_UP && b->is.what == 1) {
        swd_delete_anywhere(c, bat);
        return -1;
    } else if (message == TOUCHES) {
        const struct contact *t = VIEW(struct contact, argument);
        const struct object *other = VIEW(struct object, t->other);
        if (other->kind != A_VEHICLE) {
            SPEND(28);
            return 0;
        }
        matrix m;
        swd_copy_blocks(c, &m, VIEW(matrix, swd_in_world(c, bat)), 4);
        vector push = {m.m[8] * 0.0625f, m.m[9] * 0.0625f, m.m[10] * 0.0625f};
        uint32_t touch = IN_FRAME(12);
        swd_find_touch_of_other(c, bat, t, touch);
        vector place = VIEW(struct touch, touch)->place;
        swd_place(c, &other->at, &place, &place);
        swd_push_in_world(c, t->other, &push, &place);
        if (other->number < 0) swd_rumble_once(c, ~other->number, 20);
        if (b->is.what == 0) swd_set_timer(c, bat, 180);
        b->climb = -0.000776111f;
        if (b->flies.y > 0.0f) b->flies.y = 0.0f;
        swd_hit_somewhere(c, t->other, -25, 1);
        swd_flash(c, place_address(bat), 0x20202020u);
        b->is.flags |= GONE;
    } else if (message == HURT) {
        swd_hurt(c, bat, argument);
    }
    return 0;
}
PORT(8c09f3c0) { c->r[0] = (uint32_t)bat(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C09F940: the hive. Three come out of it when it is gone. */
PORT(8c09f940) {
    ENTER(0x8c09f940u);
    FRAME(48);
    uint32_t hive = c->r[4], message = c->r[5], argument = c->r[6];
    struct object *h = EDIT(struct object, hive);
    if (message == BEGIN) {
        h->strength = h->full_strength = 10;
    } else if (message != WRECKED) {
        swd_usual_target(c, hive, message, argument);
    } else if (!argument) {
        SPEND(16);
    } else {
        uint32_t target = swd_nearest_vehicle(c, PLACE_IN(&h->at), 32767.0f, 35);
        for (int32_t i = 0; i < 3; i++) {
            if (i) SPEND(94);
            uint32_t bat = swd_make(c, h->kit, 5, sizeof(struct bat), WITH_MOVEMENT | WITH_SMOOTH_MOVEMENT);
            struct bat *b = EDIT(struct bat, bat);
            b->is.flags |= IS_TOLD | NOT_WITH_TREE | MOVES;
            b->is.method = 0x8C09F3C0u;
            b->is.angles = h->angles;
            b->is.angles.y = swd_turned(b->is.angles.y + (float)(i * 0x2000));
            b->is.place = h->place;
            b->target = target;
            b->left = 150;
            swd_enter(c, bat);
            swd_begin_movement_at(c, bat, 0, (uint32_t)(*VIEW(int16_t, CLOCK) + 15 * i + swd_random(c) * 15 / 32768));
            swd_set_timer(c, bat, 1);
            b->is.place.y -= 0.625f;
        }
    }
    c->r[0] = 0;
}

/* 0x8C0A05A0: one that flies along route 33 */
struct flying_bat {
    struct object is;
    struct journey goes;
    uint32_t unknown[8];
};
_Static_assert(sizeof(struct flying_bat) == 244, "a bat on its route");
#define BATS_ROUTE 33
static uint32_t soon(kr_ctx *c) { return (uint32_t)(swd_random(c) * 300 / 32768 + 180); }
static void begin_flying(kr_ctx *c, uint32_t bat, struct flying_bat *b) {
    b->is.flags |= GONE;
    swd_begin_movement_at(c, bat, 0, (uint32_t)(*VIEW(int16_t, CLOCK) + swd_random(c) * 15 / 32768));
    b->goes.curve = swd_curve_of(c, BATS_ROUTE);
    b->goes.curve = swd_nearest_curve(c, b->goes.curve, &b->is.place, 22);
    b->goes.so_far = 0;
    swd_next_stretch(c, b->goes.curve, &b->goes.x, &b->goes.so_far, &b->goes.left);
    const vector *from = &VIEW(struct curve_end, VIEW(struct curve, b->goes.curve)->from)->place;
    vector *at = swd_at(bat);
    at->x = from->x;
    at->z = from->z;
    b->is.place = *at;
    if (b->is.what) {                              /* It says how many ticks from now it begins. */
        swd_set_timer(c, bat, (uint32_t)(int32_t)(int8_t)b->is.what);
        b->is.what = 0;
        b->is.flags &= ~(uint32_t)IS_TOLD;
    } else {
        b->is.what = 1;
        b->is.flags |= IS_TOLD;
        swd_set_timer(c, bat, soon(c));
    }
}
static int32_t flying_bat(kr_ctx *c, uint32_t bat, uint32_t message) {
    ENTER(0x8c0a05a0u);
    FRAME(108);
    if (message == HOW_LARGE) return sizeof(struct flying_bat);
    struct flying_bat *b = EDIT(struct flying_bat, bat);
    if (message == TICK) {
        static const vector up = {0.0f, -1.0f, 0.0f};
        swd_travel(c, &b->goes);
        vector ahead = {b->goes.x.by, 0.0f, b->goes.z.by}, *at = swd_at(bat);
        at->x = b->goes.x.at;
        at->z = b->goes.z.at;
        swd_direction(c, &ahead, &ahead);
        swd_stand_facing(c, &b->is.at, &ahead, &up);
    } else if (message == BEGIN) {
        begin_flying(c, bat, b);
    } else if (message == TIME_IS_UP && b->is.what <= 1) {
        if (b->is.what == 0) {
            swd_is_told_now(c, bat);
            b->is.what = 1;
        }
        swd_play(c, SOUNDS_OF(bat), 4, 0, place_address(bat));
        swd_set_timer(c, bat, soon(c));
    }
    return 0;
}
PORT(8c0a05a0) { c->r[0] = (uint32_t)flying_bat(c, c->r[4], c->r[5]); }

/* ---- Yoda's dwelling ------------------------------------------------------------------------------------------------------------------------- */

/* 0x8C09FB80: the shield that shows for a moment */
static int32_t shield(kr_ctx *c, uint32_t shield, uint32_t message) {
    ENTER(0x8c09fb80u);
    FRAME(8);
    if (message != REACHED) return 0;
    EDIT(struct object, swd_parent(c, shield))->flags &= ~(uint32_t)TOUCHES_SOMETHING;
    swd_stop_sound(c, VIEW(struct object, shield)->sound);
    swd_take_off(c, shield);
    swd_delete(c, shield);
    return -1;
}
PORT(8c09fb80) { c->r[0] = (uint32_t)shield(c, c->r[4], c->r[5]); }

/* 0x8C09FBE0: shows it, towards a place that is seen from the dwelling */
static void show_shield(kr_ctx *c, uint32_t dwelling, const vector *from, uint32_t piece) {
    ENTER(0x8c09fbe0u);
    FRAME(68);
    static const vector size = {5.0f, 7.0f, 5.0f};
    struct object *d = EDIT(struct object, dwelling);
    if (d->flags & TOUCHES_SOMETHING) {
        swd_begin_again(c, d->others[1]);
    } else {
        uint32_t object = swd_make(c, THE_KIT, piece, sizeof(struct object), WITH_MOVEMENT);
        struct object *s = EDIT(struct object, object);
        s->method = 0x8C09FB80u;
        d->flags |= TOUCHES_SOMETHING;
        d->others[1] = object;
        swd_hang_first(c, dwelling, object);
        if (!(d->flags & MOVES)) swd_moves_now(c, object);
        s->sound = (uint8_t)swd_keep_sound(c);
    }
    struct object *s = EDIT(struct object, d->others[1]);
    vector middle = VIEW(struct piece, swd_mark_on(c, dwelling, 0x8000u))->place;
    vector to = {from->x - middle.x, from->y - middle.y, from->z - middle.z};
    *swd_at(d->others[1]) = middle;
    swd_direction(c, &to, &to);
    swd_face(c, &s->at, &to);
    swd_stretch_world(c, &s->at, &size);
}
PORT(8c09fbe0) { show_shield(c, c->r[4], VIEW(vector, c->r[5]), c->r[6] & 0xFFFFu); }

/* 0x8C09FD40: what guns fire at it flies back to who has fired it. */
PORT(8c09fd40) {
    ENTER(0x8c09fd40u);
    FRAME(76);
    uint32_t dwelling = c->r[4];
    const struct contact *t = c->r[5] == TOUCHES ? VIEW(struct contact, c->r[6]) : NULL;
    if (t && VIEW(struct object, t->other)->kind == A_SHOT && swd_is_zone(t->bounds)) {
        struct shot *s = EDIT(struct shot, t->other);
        const matrix *at = &VIEW(struct object, dwelling)->at;
        vector from;
        swd_place_back(c, at, PLACE_IN(&s->is.at), &from);
        if (s->is.method == GUN_SHOT) {
            const vector *owner = &VIEW(struct object, swd_topmost(c, s->owner))->place;
            show_shield(c, dwelling, &from, 54);
            vector back = {owner->x - s->is.at.m[12], owner->y - s->is.at.m[13], owner->z - s->is.at.m[14]};
            swd_direction(c, &back, &back);
            if (back.z * at->m[10] + (back.x * at->m[8] + back.y * at->m[9]) > 0.0f) {
                s->flies = (vector){-s->flies.x, -s->flies.y, -s->flies.z};
            } else {
                float speed = swd_length(c, &s->flies);
                swd_face(c, &s->is.at, &back);
                s->flies = (vector){back.x * speed, back.y * speed, back.z * speed};
            }
            s->is.number = 0;
        } else if (!(VIEW(struct object, dwelling)->flags & TOUCHES_SOMETHING)) {
            show_shield(c, dwelling, &from, 54);
        }
    }
    c->r[0] = 0;
}

/* ---- the creature ---------------------------------------------------------------------------------------------------------------------------- */

/* An animal; `next`: ticks until the next ring on the water; `phase`: 1 once it has hit somebody */
static void swim(kr_ctx *c, uint32_t creature, struct animal *k) {
    if (k->is.what == ROAMS || k->is.what == FLEES) {
        swd_animal_hurries(k);
    } else if (k->is.what == CHARGES || k->is.what == RECOVERS) {
        if (--k->next == -1) {
            uint32_t object = ring(c, k->is.kit, swd_at(creature), 12);
            k->next = 6;
            lie_flat(c, object);
        }
    }
    if (k->is.what == CALMS_DOWN || k->is.what == RECOVERS) swd_animal_slows(k);
    swd_animal_goes(c, creature, k, VIEW(float, LIQUID), 63);
}
static void creature_hits(kr_ctx *c, uint32_t creature, struct animal *k, const struct contact *t) {
    struct vehicle *v = EDIT(struct vehicle, t->other);
    int16_t part = VIEW(struct object, t->part)->number;
    if (part != 1) return;
    matrix m;
    swd_copy_blocks(c, &m, VIEW(matrix, swd_in_world(c, creature)), 4);
    float up = k->is.phase == 0 ? -0.052083336f : -0.013020834f;
    uint32_t touch = IN_FRAME(60);
    swd_find_touch_of_other(c, creature, t, touch);
    vector place = VIEW(struct touch, touch)->place;
    place = (vector){place.x * 0.5f, place.y * 0.5f, place.z * 0.5f};
    swd_place(c, &v->is.at, &place, &place);        /* Nothing comes of this place. */
    v->speed.y += up;
    if (k->is.phase) return;
    if (v->is.number < 0) swd_rumble_once(c, ~v->is.number, 20);
    swd_play(c, SOUNDS_OF(creature), (uint32_t)part, 0, place_address(creature));
    swd_flash(c, place_address(t->other), 0x20404040u);
    k->is.phase = 1;
    swd_hit_somewhere(c, t->other, v->is.number < 0 ? -50 : -10, 0);
}
static void creature_touches(kr_ctx *c, uint32_t creature, struct animal *k, const struct contact *t) {
    const struct object *other = VIEW(struct object, t->other);
    if (k->is.what == ROAMS && other->kind == A_VEHICLE && VIEW(struct bounds, t->bounds)->how == 1 && t->part == creature) {
        k->is.what = CHARGES;
        k->is.phase = 0;
        swd_play(c, SOUNDS_OF(creature), 3, 0, place_address(creature));
        k->speed = 2.47f;
    } else if (other->kind == A_VEHICLE && k->is.what == CHARGES) {
        creature_hits(c, creature, k, t);
    } else if (other->kind != A_SHOT) {
        SPEND(10);
    } else if (k->is.what != ROAMS) {
        SPEND(14);
    } else {
        k->is.what = FLEES;
        k->faster = 0.050000004f;
        swd_set_timer(c, creature, 60);
    }
}
static void begin_creature(kr_ctx *c, uint32_t creature, struct animal *k) {
    k->is.flags = (k->is.flags | IS_TOLD | BOUNDS_HANG_ON) & ~(uint32_t)MOVES;
    swd_begin_animal(c, creature, k->is.number, 21);
    k->is.radius += 2.0f;
    *EDIT(float, MODEL_RADIUS(k->is.model)) += 2.0f;
}
/* 0x8C09FEE0 */
static int32_t creature(kr_ctx *c, uint32_t creature, uint32_t message, uint32_t argument) {
    ENTER(0x8c09fee0u);
    FRAME(320);
    struct animal *k = message == HOW_LARGE ? NULL : EDIT(struct animal, creature);
    switch (message) {
    case TICK:
        swim(c, creature, k);
        break;
    case BEGIN:
        begin_creature(c, creature, k);
        break;
    case TIME_IS_UP:
        if (k->is.what == FLEES) {
            k->is.what = CALMS_DOWN;
            k->faster = -0.033333335f;
        } else {
            SPEND(21);
        }
        break;
    case TOUCHES:
        creature_touches(c, creature, k, VIEW(struct contact, argument));
        break;
    case REACHED:
        if (k->is.what == CHARGES) {
            k->is.what = RECOVERS;
            k->faster = -0.025000002f;
            return -2;
        }
        SPEND(20);
        break;
    case HOW_LARGE:
        return sizeof(struct animal);
    }
    return 0;
}
PORT(8c09fee0) { c->r[0] = (uint32_t)creature(c, c->r[4], c->r[5], c->r[6]); }

/* ---- what can be shot down ---------------------------------------------------------------------------------------------------------------------- */

/* 0x8C0A08E0: a wreck of an A-wing. Three weapons fly out of it. */
PORT(8c0a08e0) {
    ENTER(0x8c0a08e0u);
    FRAME(36);
    uint32_t wing = c->r[4], message = c->r[5], argument = c->r[6];
    if (message != WRECKED) {
        swd_usual_target(c, wing, message, argument);
    } else if (!argument) {
        int16_t angle = 0;
        for (uint32_t i = 0; i < 3; i++) {
            if (i) SPEND(35);
            uint32_t thing = swd_put_weapon(c, 6 + i, swd_at(wing));
            if (!thing) continue;
            struct found *f = EDIT(struct found, thing);
            f->jumps = 2;
            uint32_t turn = (uint32_t)(int32_t)angle;
            f->flies = (vector){kr_turn_sine(turn + 0x4000u) * 0.25611663f, -0.13969998f, kr_turn_sine(turn) * 0.25611663f};
            angle = (int16_t)(angle + 0x5555);
        }
    }
    c->r[0] = 0;
}

/* 0x8C0A0A20: a tree, 100 to 105. When it falls, what has the number 29 farther on goes with it. */
PORT(8c0a0a20) {
    ENTER(0x8c0a0a20u);
    FRAME(8);
    uint32_t tree = c->r[4], message = c->r[5], argument = c->r[6];
    if (message != WRECKED) {
        swd_usual_target(c, tree, message, argument);
    } else if (!argument) {
        int16_t number = VIEW(struct object, tree)->number;
        uint32_t with_it = number >= 100 && number <= 105 ? swd_numbered_in_tree(c, number + 29) : 0;
        if (with_it) swd_send(c, with_it, HURT, 10000);
    }
    c->r[0] = 0;
}
