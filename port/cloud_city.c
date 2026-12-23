/* OpenDemolition's port: Cloud City. A shaft takes vehicles from the towers up to one of two landing platforms, wind blows them about, and
 * gates throw them ahead. In one tower everybody is frozen in carbonite who is there at the wrong time.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "arenas.h"
#include "camera.h"
#include "curves.h"
#include "effects.h"
#include "match.h"
#include "sound.h"
#include "terrain.h"
#include "things.h"

#include <math.h>
#include <stddef.h>

#define LIES_THERE 0x8C0E9384u                      /* int8_t[3]: weapons that lie about on the platforms */
enum { THE_SHAFT = 35, ITS_VIEW = 600 };                        /* numbers: of an object, and of an example */
enum { PLATFORM = 55 };                                         /* and the one behind that */

/* ---- the shaft ------------------------------------------------------------------------------------------------------------------------- */

/* What takes a vehicle up it: others[0] is the vehicle, others[1] first an example for the camera, then the platform. */
struct lift {
    struct object is;                               /* `what`: below; strength: 1 or 2 if a player has said to which side */
    uint32_t view, unknown;                         /* an example */
    struct stepper way[3];                          /* x, z and y */
    uint32_t unknown_too[4];
    float reach, down;                              /* of the camera, which is another one meanwhile */
};
_Static_assert(sizeof(struct lift) == 248 && offsetof(struct lift, way) == 0xB0 && offsetof(struct lift, reach) == 0xF0, "a lift");
enum { FLIES_IN, WAITS_BELOW, WAITS_LONGER, GOES_UP, TURNS_TO_PLATFORM, COMES_NEAR, STANDS_THERE, LEAVES, IS_SUCKED_IN = 10 };
#define FASTEST_FALL 0.29296875f

/* 0x8C0A0F20: puts a weapon onto one of the platforms for 20 seconds, one time in four */
static void put_something(kr_ctx *c) {
    ENTER(0x8c0a0f20u);
    FRAME(36);
    if (swd_random(c) & 3 || swd_all_lie_there(LIES_THERE)) return;
    uint32_t which = (uint32_t)(swd_random(c) * DROPPED_KINDS / 32768);
    int32_t platform = (swd_random(c) & 1) + PLATFORM;
    which = swd_next_to_drop(c, which, LIES_THERE, 9);
    *EDIT(int8_t, LIES_THERE + which) = 1;
    const vector *at = swd_at(swd_numbered_in_tree(c, platform));
    vector place = {at->x, 4.375f, at->z};
    uint32_t thing = swd_put_weapon(c, which + FIRST_DROPPED, &place);
    if (thing) swd_set_timer(c, thing, 1200);
}
PORT(8c0a0f20) { put_something(c); }

/* 0x8C0A1020: opens what others[0] is, a little later */
static int32_t opener(kr_ctx *c, uint32_t opener, uint32_t message) {
    ENTER(0x8c0a1020u);
    FRAME(12);
    if (message != TIME_IS_UP) return 0;
    uint32_t gate = VIEW(struct object, opener)->others[0];
    swd_begin_movement(c, gate, 0);
    swd_set_volume(c, swd_play(c, SOUNDS_OF(gate), 3, 0, place_address(gate)), 2.0f);
    if (!(VIEW(struct object, gate)->flags & MOVES)) swd_moves_now(c, gate);
    swd_delete(c, opener);
    return -1;
}
PORT(8c0a1020) { c->r[0] = (uint32_t)opener(c, c->r[4], c->r[5]); }

static void take_camera(struct lift *l, struct camera *camera) {
    l->reach = camera->reach;
    l->down = camera->down;
    camera->reach = camera->down = 0.0f;
}
static void put_camera(kr_ctx *c, uint32_t its, const vector *place, const vector *looks_at) {
    struct camera *camera = EDIT(struct camera, its);
    camera->is.place = *place;
    *swd_at(its) = *place;
    swd_look_at(c, its, looks_at->x, looks_at->y, looks_at->z);
    camera->is.angles.x += camera->down;
    swd_put_in_place(c, its);
}
static void sound_at_camera(kr_ctx *c, const struct vehicle *v) {
    if (v->camera) swd_set_volume(c, swd_play(c, *VIEW(uint32_t, SOUNDS), 26, 0, place_address(v->camera)), 0.75f);
}
static float faster_down(float speed) { return FASTEST_FALL > speed + 0.0024414062f ? speed + 0.0024414062f : FASTEST_FALL; }

/* A player says to which side with the stick or the directions. */
static void ask_player(const struct vehicle *v, struct lift *l) {
    if (v->is.number >= 0) return;
    const struct pad *pad = VIEW(struct pad, PADS + 24u * (uint32_t)~v->is.number);
    int32_t side = pad->x < -64 ? -64 : pad->x > 64 ? 64 : pad->x;
    if (pad->held & 0xC00u) side = pad->held & 0x800u ? 64 : -64;
    if (side > 63) l->is.strength = 2;
    else if (side < -63) l->is.strength = 1;
}
static void arrive(kr_ctx *c, uint32_t lift, struct lift *l, uint32_t vehicle) {
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    uint32_t platform = l->is.others[1];
    l->is.what = STANDS_THERE;
    swd_set_timer(c, lift, 60);
    swd_is_not_told(c, lift);
    v->is.flags |= FROZEN | ON_ITS_WAY | GONE | UNSEEN;
    uint32_t mark = swd_mark_on(c, platform, 0x8000u);
    matrix m;
    swd_piece_in_world(c, &m, platform, mark);
    uint32_t object = swd_make_empty(c, sizeof(struct object));
    struct object *o = EDIT(struct object, object);
    o->method = 0x8C0A1020u;
    o->others[0] = platform;
    swd_set_timer(c, object, 45);
    swd_stands_at(vehicle, platform, mark, &m);
    swd_put_in_place(c, vehicle);
    if (v->camera) swd_fly_to(c, v->camera, l->view, 60, 0);
}
static void carry(kr_ctx *c, uint32_t lift, struct lift *l, uint32_t vehicle) {
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    vector *at = swd_at(vehicle);
    switch (l->is.what) {
    case FLIES_IN: {
        matrix m;
        swd_turn_seen_from(c, &v->is.at, &l->is.at, &m);
        swd_turn_a_little(c, &v->is.at, -m.m[9] * 0.03125f, (m.m[8] - m.m[2]) * 0.03125f, m.m[1] * 0.03125f);
        break;
    }
    case GOES_UP:
        ask_player(v, l);
        swd_turn_a_little(c, &v->is.at, -0.015625f, 0.0f, 0.0f);
        v->speed.y = faster_down(v->speed.y);
        break;
    case TURNS_TO_PLATFORM:
    case COMES_NEAR:
        v->speed = (vector){0.0f, faster_down(v->speed.y), 0.0f};
        swd_step(c, 2, l->way);
        at->x = l->way[0].at;
        at->z = l->way[1].at;
        if (l->is.what == COMES_NEAR) {
            if (at->y > 4.6875f) arrive(c, lift, l, vehicle);
            else SPEND(46);
        } else if (!(at->y > -8.28125f)) {
            SPEND(57);
        } else {
            l->is.what = COMES_NEAR;
            if (v->camera) put_camera(c, v->camera, &l->is.place, at);
            else SPEND(64);
        }
        break;
    case IS_SUCKED_IN:
        v->speed = (vector){0.0f, 0.0f, 0.0f};
        swd_step(c, 3, l->way);
        *at = (vector){l->way[0].at, l->way[2].at, l->way[1].at};
        swd_turn_a_little(c, &v->is.at, -v->is.at.m[9] * 0.0625f, 0.0f, -v->is.at.m[1] * 0.0625f);
        if (l->is.phase-- == 0) {
            swd_straighten(c, &v->is.at);
            l->is.phase = 8;
        }
        break;
    }
    at->x += v->speed.x;
    at->y += v->speed.y;
    at->z += v->speed.z;
}
static void go_up(kr_ctx *c, uint32_t lift, struct lift *l, struct vehicle *v) {
    if (l->is.what == WAITS_LONGER) swd_is_told_now(c, lift);
    l->is.what = WAITS_LONGER;
    sound_at_camera(c, v);
    v->is.flags &= ~(uint32_t)UNSEEN;
    v->speed = (vector){0.0f, -0.34924996f, 0.0f};
    swd_set_timer(c, lift, 71);
    l->is.strength = 0;
}
/* It is as high as it gets. The way to the platform takes as long as it takes to fall down to it. */
static void choose_platform(kr_ctx *c, struct lift *l, struct vehicle *v) {
    uint16_t side = (uint16_t)l->is.strength;
    int32_t number = side == 0 ? (swd_random(c) & 1) + PLATFORM : side == 1 ? PLATFORM + 1 : PLATFORM;
    l->view = swd_numbered(c, EXAMPLES, number + 546, 0);
    l->is.place = VIEW(struct object, l->view)->place;
    uint32_t platform = swd_numbered_in_tree(c, number);
    const vector *to = swd_at(platform), *at = PLACE_IN(&v->is.at);
    l->is.others[1] = platform;
    struct both way[2] = {{at->x, to->x}, {at->z, to->z}};
    static const struct both still[2];
    int32_t ticks = whole((FASTEST_FALL - v->speed.y) * 409.6f);
    float t = (float)ticks, then = (t * (0.0012207031f * t) + v->speed.y * t) + at->y;
    swd_begin_steps(c, way, still, 2, l->way, 1.0f / (float)(whole((4.84375f - then) * 3.4133334f) + ticks));
    v->is.flags &= ~(uint32_t)GONE;
}
static int32_t lift(kr_ctx *c, uint32_t lift, uint32_t message) {
    ENTER(0x8c0a10c0u);
    FRAME(208);
    struct lift *l = EDIT(struct lift, lift);
    uint32_t vehicle = l->is.others[0];
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    if (message == TICK) {
        carry(c, lift, l, vehicle);
        return 0;
    }
    if (message != TIME_IS_UP) return 0;
    switch (l->is.what++) {
    case FLIES_IN:
        swd_put_in_place(c, vehicle);
        if (v->camera && l->is.others[1]) {
            take_camera(l, EDIT(struct camera, v->camera));
            swd_fly_to(c, v->camera, l->is.others[1], 120, 1);
        }
        v->is.flags |= UNSEEN;
        swd_is_not_told(c, lift);
        swd_set_timer(c, lift, 120);
        break;
    case WAITS_LONGER:
        swd_set_timer(c, lift, 120);
        break;
    case IS_SUCKED_IN:
        swd_straighten(c, &v->is.at);
        if (v->camera) {
            const struct object *view = VIEW(struct object, l->view = swd_numbered(c, EXAMPLES, ITS_VIEW, 0));
            take_camera(l, EDIT(struct camera, v->camera));
            put_camera(c, v->camera, &view->place, swd_at(vehicle));
        }
        go_up(c, lift, l, v);
        break;
    case WAITS_BELOW:
        go_up(c, lift, l, v);
        break;
    case GOES_UP:
        choose_platform(c, l, v);
        break;
    case STANDS_THERE:
        sound_at_camera(c, v);
        v->is.flags &= ~(uint32_t)UNSEEN;
        v->speed = (vector){v->is.at.m[8] * 0.10477498f, v->is.at.m[9] * 0.10477498f, v->is.at.m[10] * 0.10477498f};
        swd_is_told_now(c, lift);
        swd_set_timer(c, lift, 71);
        break;
    case LEAVES:
        if (v->camera) {
            struct camera *camera = EDIT(struct camera, v->camera);
            camera->is.flags &= ~(uint32_t)FLIES_BY;
            camera->reach = l->reach;
            camera->down = l->down;
            swd_camera_jumps(c, v->camera);
        }
        swd_is_free_again(c, vehicle);
        swd_delete(c, lift);
        return -1;
    default:
        if (l->is.what > IS_SUCKED_IN) SPEND(23);
    }
    return 0;
}
PORT(8c0a10c0) { c->r[0] = (uint32_t)lift(c, c->r[4], c->r[5]); }

/* 0x8C0A0C00: the arena itself. Twice a second it looks whether somebody has fallen off: he gets into the shaft. */
static void catch(kr_ctx *c, uint32_t vehicle) {
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    uint32_t shaft = swd_numbered_in_tree(c, THE_SHAFT), mark = swd_mark_on(c, shaft, 0x8000u);
    const struct object *s = VIEW(struct object, shaft);
    uint32_t object = swd_make_empty(c, sizeof(struct lift));
    struct lift *l = EDIT(struct lift, object);
    l->is.method = 0x8C0A10C0u;
    swd_set_volume(c, v->is.sound, 0.0f);
    l->is.what = WAITS_BELOW;
    l->is.others[0] = vehicle;
    swd_copy_blocks(c, &l->is.at, &s->at, 4);
    l->is.place = *PLACE_IN(&s->at);
    swd_set_timer(c, object, 120);
    swd_is_not_told(c, vehicle);
    v->is.flags |= FROZEN | ON_ITS_WAY | GONE | UNSEEN;
    swd_comes_out_at(c, vehicle, shaft, mark);
    swd_put_in_place(c, vehicle);
    if (!v->camera) return;
    struct camera *camera = EDIT(struct camera, v->camera);
    l->view = swd_numbered(c, EXAMPLES, ITS_VIEW, 0);
    take_camera(l, camera);
    camera->is.flags |= FLIES_BY | IS_BEHIND;
    camera->flies = (vector){0.0f, 0.0f, 0.0f};
    swd_fly_to(c, v->camera, l->view, 120, 1);
}
PORT(8c0a0c00) {
    ENTER(0x8c0a0c00u);
    FRAME(112);
    uint32_t arena = c->r[4], message = c->r[5];
    if (message == TAKEN) {
        swd_weapon_is_taken(arena, c->r[6], LIES_THERE);
    } else if (message == DESTROYED) {
        swd_nothing(c);
    } else if (message == BEGIN || message == TIME_IS_UP) {
        if (message == BEGIN) {
            *EDIT(uint32_t, CLIPPED) = 1;
            for (uint32_t i = 0; i < DROPPED_KINDS; i++) *EDIT(int8_t, LIES_THERE + i) = 0;
        }
        EACH_NODE(node, ALL, 188) {
            const struct object *o = VIEW(struct object, THING_AT(node));
            if (o->kind == A_VEHICLE && !(o->flags & FROZEN) && o->at.m[13] > 30.0f) catch(c, THING_AT(node));
        }
        struct object *a = EDIT(struct object, arena);
        if (a->phase-- == 0) {
            a->phase = 7;
            swd_direct(c);
        }
        swd_set_timer(c, arena, 30);
    }
    c->r[0] = 0;
}

/* 0x8C0A2A60: the wind tunnel below sucks vehicles in. */
static void suck_in(kr_ctx *c, const struct object *tunnel, uint32_t vehicle) {
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    uint32_t object = swd_make_empty(c, sizeof(struct lift));
    struct lift *l = EDIT(struct lift, object);
    l->is.method = 0x8C0A10C0u;
    swd_sound_of_passage(c, vehicle);
    swd_set_volume(c, v->is.sound, 0.0f);
    l->is.what = IS_SUCKED_IN;
    v->is.flags = (v->is.flags & ~(uint32_t)UNSEEN) | FROZEN | ON_ITS_WAY | GONE;
    l->is.others[0] = vehicle;
    swd_copy_blocks(c, &l->is.at, &tunnel->at, 4);
    const vector *to = PLACE_IN(&tunnel->at), *at = swd_at(vehicle);
    l->is.place = *to;
    struct both way[3] = {{at->x, to->x}, {at->z, to->z}, {at->y, to->y - 15.625f}};
    struct both speed[3] = {{v->speed.x, 0.0f}, {v->speed.z, 0.0f}, {v->speed.y, -0.14648438f}};
    swd_begin_steps(c, way, speed, 3, l->way, 0.016666668f);
    swd_set_timer(c, object, 60);
    swd_is_told_now(c, object);
    swd_is_not_told(c, vehicle);
    if (!v->camera) return;
    struct camera *camera = EDIT(struct camera, v->camera);
    camera->is.flags |= FLIES_BY | IS_BEHIND;
    camera->flies = (vector){0.0f, 0.0f, 0.0f};
}
PORT(8c0a2a60) {
    ENTER(0x8c0a2a60u);
    FRAME(76);
    uint32_t tunnel = c->r[4], message = c->r[5], argument = c->r[6];
    struct object *o = EDIT(struct object, tunnel);
    if (message == BEGIN) {
        o->sound = (uint8_t)swd_play(c, SOUNDS_OF(tunnel), 0, IS_MOVED, place_address(tunnel));
    } else if (message == END) {
        swd_stop_sound(c, o->sound);
    } else if (message == TOUCHES && swd_is_zone(VIEW(struct contact, argument)->bounds)) {
        uint32_t vehicle = VIEW(struct contact, argument)->other;
        const struct object *v = VIEW(struct object, vehicle);
        if (v->kind == A_VEHICLE && !(v->flags & FROZEN)) suck_in(c, o, vehicle);
    } else {
        swd_usual_target(c, tunnel, message, argument);
    }
    c->r[0] = 0;
}

/* ---- towers ------------------------------------------------------------------------------------------------------------------------------ */

static const struct passes THROUGH_A_TOWER = {
    .method = 0x8c0a19c0u, .flight = 120, .unseen = 120, .speed = 0.20954996f, .volume = 2.0f, .comes_out = 61
};
PORT(8c0a19c0) { c->r[0] = (uint32_t)swd_pass(c, &THROUGH_A_TOWER, c->r[4], c->r[5]); }

/* 0x8C0A1C40: from 33 and 34 it goes to the shaft, from the others to another one. */
#define LEADS_TO     0x8C0E93B8u                    /* int32_t[], from number 81 on */
#define VIEW_OF(to)  (*VIEW(int32_t, 0x8C0E9244u + 4u * (uint32_t)(to)))       /* the example for the camera */
static int leads_to_shaft(int16_t number) { return number == 33 || number == 34; }
static void go_in(kr_ctx *c, uint32_t tower, uint32_t vehicle) {
    int16_t number = VIEW(struct object, tower)->number;
    int32_t to = THE_SHAFT, example = ITS_VIEW;
    uint32_t method = 0x8C0A10C0u, passage;
    if (leads_to_shaft(number)) {
        passage = swd_make_empty(c, sizeof(struct lift));
        put_something(c);
    } else {
        passage = swd_make_empty(c, sizeof(struct passage));
        to = *VIEW(int32_t, LEADS_TO + (number > 80 ? 4u * (uint32_t)(number - 81) : 0u));
        example = VIEW_OF(to);
        method = THROUGH_A_TOWER.method;
    }
    uint32_t holder = swd_holder(c, tower);
    swd_sound_of_passage(c, vehicle);
    swd_take_in(c, passage, vehicle, method);
    uint32_t exit = swd_numbered_in_tree(c, to), out = swd_way_out(c, exit, THE_WAY_OUT);
    if (out) {
        swd_comes_out_at(c, vehicle, exit, out);
        vector in = swd_way_in(c, tower, holder);
        swd_goes_into(c, passage, &in, example);
        struct object *e = EDIT(struct object, exit);
        if (e->what == 0) {
            e->what = 1;
            swd_set_timer(c, exit, 98);
        }
    }
    swd_passes(c, passage);
}
PORT(8c0a1c40) {
    ENTER(0x8c0a1c40u);
    FRAME(232);
    uint32_t tower = c->r[4], message = c->r[5], argument = c->r[6];
    if (message == BEGIN) {
        swd_hide_marks(c, tower, 11);
        if (leads_to_shaft(VIEW(struct object, tower)->number)) {
            uint32_t sign = swd_make(c, VIEW(struct object, tower)->kit, 13, sizeof(struct object), WITH_MOVEMENT);
            uint32_t mark = swd_mark_on(c, tower, 0x8003u);
            EDIT(struct object, sign)->flags |= GONE;
            swd_hang_on_piece(c, tower, mark, sign);
            swd_moves_now(c, sign);
        }
    } else if (message == HURT) {
        swd_hurt(c, tower, argument);
    } else if (message == TOUCHES) {
        const struct contact *t = VIEW(struct contact, argument);
        const struct object *other = VIEW(struct object, t->other);
        if (!swd_is_zone(t->bounds)) {
            if (other->kind == A_SHOT) swd_hurt(c, t->part, (uint16_t)other->strength);
        } else if (other->kind == A_VEHICLE && !(other->flags & FROZEN)) {
            go_in(c, tower, t->other);
        }
    }
    c->r[0] = 0;
}

/* 0x8C0A2160: the stations: numbers from 52 on give energy. */
static int32_t station(kr_ctx *c, uint32_t station, uint32_t message, uint32_t argument) {
    ENTER(0x8c0a2160u);
    FRAME(20);
    static const struct station_costs costs = {.same = 33, .burst = 20, .used = 20, .other = 26};
    int16_t number = message == HOW_LARGE ? 0 : VIEW(struct object, station)->number;
    if (message != BEGIN) return swd_usual_station(c, station, message, argument, number > 51, 1, costs);
    if (swd_begin_station(c, station, number > 51) && number >= 49 && number <= 54) {
        swd_hide_signs(c, station, number > 51 ? 2 : 1, 0, 38);
        swd_look_full(c, station);
    }
    return 0;
}
PORT(8c0a2160) { c->r[0] = (uint32_t)station(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C0A2940: a landing platform, with something on it that always moves */
static int32_t platform(kr_ctx *c, uint32_t platform, uint32_t message, uint32_t argument) {
    ENTER(0x8c0a2940u);
    FRAME(12);
    struct object *p = EDIT(struct object, platform);
    if (message == BEGIN) {
        swd_moves_no_more(c, platform);
        uint32_t part = swd_part(c, platform, 1);
        if (part) {
            swd_moves_now(c, part);
            EDIT(struct object, part)->method = A_USUAL_TARGET;
        }
    } else if (message == TIME_IS_UP) {
        swd_begin_movement(c, platform, 0);
        swd_moves_now(c, platform);
        swd_play(c, SOUNDS_OF(platform), 3, 0, place_address(platform));
    } else if (message == REACHED) {
        if (p->flags & MOVES) swd_moves_no_more(c, platform);
        swd_put_in_place(c, argument);
        return -1;
    }
    return swd_usual_target(c, platform, message, argument);
}
PORT(8c0a2940) { c->r[0] = (uint32_t)platform(c, c->r[4], c->r[5], c->r[6]); }

/* ---- wind --------------------------------------------------------------------------------------------------------------------------------- */

/* 0x8C0A2380: two fans, which turn for eight seconds now and then. Who is before them then is blown away. */
struct fans {
    struct object is;                               /* `what`: below */
    uint32_t fans[2], winds[2];                     /* objects, */
    uint32_t box;                                   /* and what vehicles touch, too */
    float radius;                                   /* its own; it reaches farther while there is wind */
    float turns, fast;                              /* angles a tick; 0 to 1 */
};
_Static_assert(sizeof(struct fans) == 200 && offsetof(struct fans, box) == 0xB8, "the fans");
enum { STAND_STILL, START, BLOW, SLOW_DOWN, ARE_WRECKED = 100 };
static void sound_of_fans(kr_ctx *c, const struct fans *f) {
    swd_set_pitch(c, f->is.sound, f->fast);
    swd_set_volume(c, f->is.sound, f->fast + f->fast);
}
static void turn_fans(kr_ctx *c, struct fans *f, uint32_t ticks) {
    if (f->is.what > SLOW_DOWN) SPEND(4);
    if (f->is.what == STAND_STILL || f->is.what > SLOW_DOWN) return;
    if (f->is.what == START) {
        f->fast = 1.0f > f->fast + 0.015000001f ? f->fast + 0.015000001f : 1.0f;
        f->turns += 109.22667f;
        sound_of_fans(c, f);
    } else if (f->is.what == SLOW_DOWN) {
        f->fast = f->fast - 0.015000001f > 0.1f ? f->fast - 0.015000001f : 0.1f;
        f->turns -= 109.22667f;
        sound_of_fans(c, f);
    }
    for (int i = 0; i < 2; i++) {
        if (i) SPEND(21);
        float *angle = &EDIT(struct object, f->fans[i])->angles.z;
        *angle = swd_turned(*angle + (float)whole(f->turns));
        if (ticks) swd_turn_in_place(c, f->fans[i]);
    }
}
static void let_wind_blow(kr_ctx *c, uint32_t fans, struct fans *f) {
    EDIT(struct object, f->box)->flags &= ~(uint32_t)GONE;
    swd_set_timer(c, fans, 480);
    f->is.radius = 18.0f;
    for (int i = 0; i < 2; i++) {
        if (i) SPEND(62);
        uint32_t wind = swd_make(c, f->is.kit, 12, sizeof(struct object), WITH_MOVEMENT);
        struct object *w = EDIT(struct object, wind);
        const struct object *fan = VIEW(struct object, f->fans[i]);
        w->flags |= GONE;
        vector ahead = {fan->at.m[8], fan->at.m[9], fan->at.m[10]};
        swd_face(c, &w->at, &ahead);
        *swd_at(wind) = *PLACE_IN(&fan->at);
        swd_hang_last(c, swd_parent(c, f->fans[i]), wind);
        swd_moves_now(c, wind);
        f->winds[i] = wind;
    }
}
static void take_wind(kr_ctx *c, uint32_t wind) {
    swd_take_off(c, wind);
    swd_delete_with_shadow(c, wind);
}
static void fans_go_on(kr_ctx *c, uint32_t fans, struct fans *f) {
    switch (f->is.what++) {
    case STAND_STILL:
        swd_is_told_now(c, fans);
        f->turns = 109.22667f;
        f->fast = 0.1f;
        f->is.sound = (uint8_t)swd_play(c, SOUNDS_OF(fans), 1, IS_MOVED, place_address(fans));
        sound_of_fans(c, f);
        swd_set_timer(c, fans, 60);
        break;
    case START:
        let_wind_blow(c, fans, f);
        break;
    case BLOW:
        swd_set_timer(c, fans, 60);
        EDIT(struct object, f->box)->flags |= GONE;
        f->is.radius = f->radius;
        take_wind(c, f->winds[0]);
        take_wind(c, f->winds[1]);
        f->winds[0] = f->winds[1] = 0;
        break;
    case SLOW_DOWN:
        swd_is_not_told(c, fans);
        f->is.what = STAND_STILL;
        swd_set_timer(c, fans, (uint32_t)(swd_random(c) * 600 / 32768 + 600));
        swd_stop_sound(c, f->is.sound);
        f->is.sound = 0;
        break;
    default:
        SPEND(13);
    }
}
static void fans_touch(kr_ctx *c, uint32_t fans, const struct contact *t) {
    const struct object *other = VIEW(struct object, t->other);
    if (!swd_is_zone(t->bounds)) {
        if (other->kind == A_SHOT) swd_hurt(c, fans, (uint16_t)other->strength);
        return;
    }
    if (other->kind != A_VEHICLE) {
        SPEND(51);
        return;
    }
    matrix m;
    swd_copy_blocks(c, &m, VIEW(matrix, swd_in_world(c, fans)), 4);
    vector push = {m.m[8] * 0.03125f, m.m[9] * 0.03125f - 0.0075f, m.m[10] * 0.03125f};
    uint32_t touch = IN_FRAME(16);
    swd_find_touch_of_other(c, fans, t, touch);
    vector place = VIEW(struct touch, touch)->place;
    place = (vector){place.x * 0.25f, place.y * 0.25f, place.z * 0.25f};
    swd_place(c, &other->at, &place, &place);
    if (!(other->flags & CAN_BE_SEEN) || other->number > 0) push = (vector){push.x * 0.25f, push.y * 0.25f, push.z * 0.25f};
    swd_push_in_world(c, t->other, &push, &place);
    if (other->number < 0) swd_rumble_once(c, ~other->number, 20);
}
static int32_t fans(kr_ctx *c, uint32_t fans, uint32_t message, uint32_t argument) {
    ENTER(0x8c0a2380u);
    FRAME(252);
    struct fans *f = message == HOW_LARGE ? NULL : EDIT(struct fans, fans);
    switch (message) {
    case TICK:
        turn_fans(c, f, argument);
        break;
    case BEGIN:
        f->fans[0] = swd_part(c, fans, 1);
        f->fans[1] = swd_part(c, fans, 2);
        f->box = swd_part(c, fans, 3);
        f->radius = f->is.radius;
        swd_set_timer(c, fans, 60);
        break;
    case TIME_IS_UP:
        fans_go_on(c, fans, f);
        break;
    case TOUCHES:
        fans_touch(c, fans, VIEW(struct contact, argument));
        break;
    case HOW_LARGE:
        return sizeof(struct fans);
    case HURT:
        swd_hurt(c, fans, argument);
        break;
    case WRECKED:
        if (argument) {
            SPEND(8);
            break;
        }
        if (f->winds[0]) take_wind(c, f->winds[0]);
        if (f->winds[1]) take_wind(c, f->winds[1]);
        swd_stop_sound(c, f->is.sound);
        f->is.sound = 0;
        f->is.what = ARE_WRECKED;
        break;
    }
    return 0;
}
PORT(8c0a2380) { c->r[0] = (uint32_t)fans(c, c->r[4], c->r[5], c->r[6]); }

/* ---- gates that throw ahead ------------------------------------------------------------------------------------------------------------------ */

/* 0x8C0A2CC0: a ring that flies out of one. `place` is how far in a tick. */
static int32_t ring(kr_ctx *c, uint32_t ring, uint32_t message) {
    ENTER(0x8c0a2cc0u);
    FRAME(4);
    struct object *r = EDIT(struct object, ring);
    if (message == TICK) {
        vector *at = swd_at(ring);
        at->x += r->place.x;
        at->y += r->place.y;
        at->z += r->place.z;
        r->angles.z += 512.0f;
        swd_turn_in_place(c, ring);
    } else if (message == REACHED) {
        swd_delete_second(c, ring);
        return -1;
    }
    return 0;
}
PORT(8c0a2cc0) { c->r[0] = (uint32_t)ring(c, c->r[4], c->r[5]); }

/* 0x8C0A2D40 */
struct accelerator {
    struct object is;                               /* `what`: bit 0: rings fly to the front, bit 1: to the back */
    struct list in_it;
    int16_t next[2], rings[2];                      /* for both sides: ticks until the next two rings, and how often still */
};
_Static_assert(sizeof(struct accelerator) == 188, "an accelerator");
#define NO_PLACE 0x8C0DEC78u                        /* vector: 0, 0, 0 */
static void send_rings(kr_ctx *c, uint32_t gate, struct accelerator *a) {
    for (uint32_t side = 0; side < 2; side++) {
        if (side) SPEND(131);
        if (!((int8_t)a->is.what >> side & 1) || --a->next[side] != -1) continue;
        for (uint32_t i = 0; i < 2; i++) {
            if (i) SPEND(73);
            uint32_t object = swd_effect(c, NO_PLACE, 120);
            uint32_t piece = swd_piece_numbered(c, a->is.kit, 11, 0x8000u + i + 2u * side);
            struct object *r = EDIT(struct object, object);
            r->flags |= FACES_US_AS_IT_IS;
            r->kind = A_WEAPON;
            r->angles.z = (float)swd_random(c);
            r->method = 0x8C0A2CC0u;
            swd_piece_in_world(c, &r->at, gate, piece);
            r->place = (vector){r->at.m[8] * 0.20000002f, r->at.m[9] * 0.20000002f, r->at.m[10] * 0.20000002f};
            swd_turn_in_place(c, object);
            swd_is_told_now(c, object);
            swd_take_radius(c, object);
        }
        if (--a->rings[side]) a->next[side] = 3;
        else a->is.what &= (uint8_t)~(1u << side);
    }
    if (!a->is.what) swd_is_not_told(c, gate);
}
static uint32_t list_of(uint32_t gate) { return gate + (uint32_t)offsetof(struct accelerator, in_it); }
static void accelerate(kr_ctx *c, uint32_t gate, struct accelerator *a, uint32_t vehicle) {
    uint32_t node = swd_node_of(c, list_of(gate), vehicle);
    if (!node) {
        node = swd_first_time_in(c, list_of(gate), &a->is.at, vehicle);
        if (!a->is.what) swd_is_told_now(c, gate);
        uint32_t side = VIEW(struct node, node)->time & FROM_BEHIND ? 1 : 0;
        a->is.what |= (uint8_t)(1u << side);
        a->next[side] = 0;
        a->rings[side] = 6;
        swd_play(c, *VIEW(uint32_t, SOUNDS), 59, 0, place_address(gate));
        swd_set_timer(c, gate, 30);
    }
    swd_push_along(c, &a->is.at, vehicle, node, 0.08149166f);
}
static int32_t accelerator(kr_ctx *c, uint32_t gate, uint32_t message, uint32_t argument) {
    ENTER(0x8c0a2d40u);
    FRAME(132);
    struct accelerator *a = message == HOW_LARGE ? NULL : EDIT(struct accelerator, gate);
    switch (message) {
    case TICK:
        send_rings(c, gate, a);
        break;
    case BEGIN:
        a->in_it = (struct list){list_of(gate) + 4u, 0, list_of(gate)};
        break;
    case TIME_IS_UP:
        swd_forget_who_left(c, gate, list_of(gate));
        break;
    case TOUCHES: {
        const struct contact *t = VIEW(struct contact, argument);
        const struct object *other = VIEW(struct object, t->other);
        if (!swd_is_zone(t->bounds)) swd_hurt_by_shot(c, t);
        else if (other->kind != A_VEHICLE) SPEND(54);
        else if (other->flags & FROZEN) SPEND(60);
        else accelerate(c, gate, a, t->other);
        break;
    }
    case END:
        swd_empty(c, list_of(gate));
        break;
    case HOW_LARGE:
        return sizeof(struct accelerator);
    case HURT:
        swd_hurt(c, gate, argument);
        break;
    }
    return 0;
}
PORT(8c0a2d40) { c->r[0] = (uint32_t)accelerator(c, c->r[4], c->r[5], c->r[6]); }

/* ---- the tower with the carbonite, and its bridge ---------------------------------------------------------------------------------------------- */

/* 0x8C0A3220: on the bridge is a switch, which turns red for six seconds when somebody drives onto it or shoots at it. Bridges 36, 38
 * and 40 have one, for the tower with the next number. */
static void set_switch(kr_ctx *c, uint32_t part, float to) {
    swd_begin_movement_at(c, part, 0, 0);
    swd_move_on(c, part, to);
}
PORT(8c0a3220) {
    ENTER(0x8c0a3220u);
    FRAME(24);
    uint32_t bridge = c->r[4], message = c->r[5], argument = c->r[6];
    struct object *b = EDIT(struct object, bridge);
    if (message == BEGIN) {
        uint32_t part = swd_part(c, bridge, 1);
        if (b->number == 36 || b->number == 38 || b->number == 40) {
            b->flags |= BOUNDS_HANG_ON;
            set_switch(c, part, 0.0f);
            EDIT(struct object, part)->flags |= MOVES;
        } else {
            EDIT(struct object, part)->flags |= UNSEEN | GONE;
        }
        for (uint32_t child = b->child; child;) {
            const struct object *o = VIEW(struct object, child);
            if (o->number != 1 && o->movement) {
                SPEND(33);
                b->flags |= MOVES;
                break;
            }
            child = o->sibling;
            if (child) SPEND(13);
        }
    } else if (message == TIME_IS_UP) {
        uint32_t part = swd_part(c, bridge, 1);
        b->what = 0;
        if (part) set_switch(c, part, 0.0f);
    } else if (message == TOUCHES && b->what == 0 && swd_is_zone(VIEW(struct contact, argument)->bounds)) {
        uint8_t kind = VIEW(struct object, VIEW(struct contact, argument)->other)->kind;
        if (kind == A_VEHICLE || kind == A_SHOT) {
            uint32_t tower = swd_numbered_in_tree(c, b->number + 1), part = swd_part(c, bridge, 1);
            swd_send(c, tower, SPECIAL, 0);
            b->what = 1;
            if (part) set_switch(c, part, 2.0f);
            swd_set_timer(c, bridge, 360);
        }
    } else {
        swd_usual_target(c, bridge, message, argument);
    }
    c->r[0] = 0;
}

/* 0x8C0A3460: a cloud out of the tower, which gets larger. `place` is how far it goes in a tick. */
#define LARGER 0x8C0DEC90u                          /* vector: by so much in a tick */
static int32_t cloud(kr_ctx *c, uint32_t cloud, uint32_t message) {
    ENTER(0x8c0a3460u);
    FRAME(4);
    struct object *o = EDIT(struct object, cloud);
    if (message == TICK) {
        vector *at = swd_at(cloud);
        at->x += o->place.x;
        at->y += o->place.y;
        at->z += o->place.z;
        swd_stretched(c, &o->at, VIEW(vector, LARGER), &o->at);
    } else if (message == REACHED) {
        swd_delete_anywhere(c, cloud);
        return -1;
    }
    return 0;
}
PORT(8c0a3460) { c->r[0] = (uint32_t)cloud(c, c->r[4], c->r[5]); }

/* 0x8C0A34E0: the tower. Three seconds long who drives through is frozen. `what`: 255, or which cloud is next */
enum { DOES_NOTHING = 255 };
#define NO_TURN     0x8C0E8BECu                     /* matrix */
#define SMALL_CLOUD 0x8C0DECB0u                     /* vector */
PORT(8c0a34e0) {
    ENTER(0x8c0a34e0u);
    FRAME(44);
    uint32_t tower = c->r[4], message = c->r[5], argument = c->r[6];
    struct object *o = EDIT(struct object, tower);
    if (message == TICK) {
        if (o->phase-- == 0) {
            uint32_t object = swd_make(c, THE_KIT, o->what & 1 ? 122 : 123, sizeof(struct object), WITH_MOVEMENT);
            uint32_t piece = swd_piece_numbered(c, o->kit, 1, 0x8000u);
            struct object *p = EDIT(struct object, object);
            p->flags = IS_TOLD | GONE | FACES_US | MOVES;
            p->kind = A_WEAPON;
            p->method = 0x8C0A3460u;
            swd_piece_in_world(c, &p->at, tower, piece);
            const float *ahead = &p->at.m[8], fast = 0.116666675f;
            p->place.x = (ahead[0] * fast + (float)swd_random(c) * 3.8146973e-06f) - 0.0625f;
            p->place.y = ahead[1] * fast;
            p->place.z = (ahead[2] * fast + (float)swd_random(c) * 3.8146973e-06f) - 0.0625f;
            swd_stretched(c, VIEW(matrix, NO_TURN), VIEW(vector, SMALL_CLOUD), &p->at);
            swd_enter_lists(c, object);
            o->what ^= 1;
            o->phase = (uint8_t)(swd_random(c) / 16384 + 4);
        }
    } else if (message == BEGIN) {
        o->what = DOES_NOTHING;
        if (!(o->flags & MOVES) && swd_has_movement(c, tower)) o->flags |= MOVES;
    } else if (message == TIME_IS_UP) {
        swd_is_not_told(c, tower);
        o->what = DOES_NOTHING;
    } else if (message == TOUCHES && (int8_t)o->what >= 0 && swd_is_zone(VIEW(struct contact, argument)->bounds)) {
        uint32_t vehicle = VIEW(struct contact, argument)->other;
        const struct object *v = VIEW(struct object, vehicle);
        if (v->kind != A_VEHICLE) {
            SPEND(23);
        } else if (v->flags & FROZEN) {
            SPEND(27);
        } else {
            uint32_t block = swd_freeze(c, vehicle, 100);
            if (block) swd_set_timer(c, block, 0);
            else SPEND(34);
        }
    } else if (message == SPECIAL) {
        if (o->piece == 1) {
            swd_play(c, SOUNDS_OF(tower), 2, 0, place_address(tower));
            o->what = 0;
            o->phase = 0;
            swd_is_told_now(c, tower);
            swd_set_timer(c, tower, 180);
        }
    } else {
        swd_usual_target(c, tower, message, argument);
    }
    c->r[0] = 0;
}
