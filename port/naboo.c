/* OpenDemolition's port: Naboo: doves that fly off when somebody comes, gates that open in pairs, statues that let go of a ball, a throne
 * that throws one into the air, and a game with pawns on a board, which stay where one pushes them.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "arenas.h"
#include "camera.h"
#include "effects.h"
#include "graphics.h"
#include "match.h"
#include "sound.h"
#include "terrain.h"
#include "things.h"

#include <math.h>
#include <stddef.h>

#define LIES_THERE 0x8C0E93F8u                      /* int8_t[3]: which of the dropped weapons do (arenas.h) */
#define SPARKS_FLY 0x8C0DEDFCu                      /* vector */

/* ---- doves ------------------------------------------------------------------------------------------------------------------------------------- */

enum { DOVES = 6, FIRST_PLACE = 1024, PLACES = 9 }; /* Where they sit are examples with these numbers. */
struct flock {
    struct object is;                               /* strength: where it is; `phase`: how many have got there */
    int32_t rests;                                  /* At 0 they fly on even if nobody comes. */
    uint32_t doves[DOVES];
};
_Static_assert(sizeof(struct flock) == 196, "a flock");
struct dove {
    struct object is;                               /* `what`: below */
    uint32_t unknown, flock;
    vector beside;                                  /* where it sits, from the middle */
    uint32_t unknown_too;
    int32_t left;                                   /* ticks of this half of its flight */
    struct stepper up[4], down[4];                  /* the two halves: x, y, z, and how it is turned */
    float time, beats;                              /* of its movement, and how fast that is */
};
_Static_assert(sizeof(struct dove) == 332 && offsetof(struct dove, down) == 0x104, "a dove");
enum { SITS, RISES, COMES_DOWN };

/* 0x8C0A93A0 */
static float beside(kr_ctx *c) { return (float)swd_random(c) * 0.00011444092f - 1.875f; }
static void fly(kr_ctx *c, uint32_t dove, struct dove *d) {
    if (d->is.what != SITS) d->beats = fabsf(d->up[1].by) * 96.0f + 1.0f;
    d->time += d->beats;
    swd_move_on(c, dove, d->time);
    if (d->is.what != RISES && d->is.what != COMES_DOWN) return;
    if (--d->left <= 0 && d->is.what == RISES) {
        d->left = 300 - 1;
        d->is.what = COMES_DOWN;
    }
    if (d->left <= 0) {
        d->is.what = SITS;
        swd_begin_movement_at(c, dove, 2, (uint32_t)whole(d->time));
        d->beats = 1.0f;
        if (VIEW(struct object, d->flock)->method) swd_send(c, d->flock, SPECIAL, 1);
        else SPEND(73);
        return;
    }
    struct stepper *s = d->is.what == RISES ? d->up : d->down;
    swd_step(c, 4, s);
    *swd_at(dove) = (vector){s[0].at, s[1].at, s[2].at};
    d->is.angles.y = (float)whole(s[3].at);
    d->is.angles.x = fabsf(s[1].by) * 65536.0f;
    swd_turn_in_place(c, dove);
}
static void fly_to(kr_ctx *c, uint32_t dove, struct dove *d, int32_t where) {
    const vector *to = PLACE_IN(&VIEW(struct object, swd_numbered(c, EXAMPLES, where, 0))->at), *at = swd_at(dove);
    vector way = {to->x - at->x, to->y - at->y, to->z - at->z}, ahead;
    d->beside.x = beside(c);
    d->beside.z = beside(c);
    way.x += d->beside.x;
    way.z += d->beside.z;
    swd_direction(c, &way, &ahead);
    float high = (float)swd_random(c) * 4.7683716e-05f + (to->y - 7.8125f);
    float turn = (float)swd_angle(c, way.x, way.z);
    vector middle = {way.x * 0.5f + at->x, high, way.z * 0.5f + at->z};
    struct both from_to[4] = {{at->x, middle.x}, {at->y, high}, {at->z, middle.z}, {d->is.angles.y, turn}};
    struct both speed[4] = {{0.0f, ahead.x * 25.145996f}, {-13.183594f, 0.0f}, {0.0f, ahead.z * 25.145996f}, {0.0f, 0.0f}};
    swd_begin_steps(c, from_to, speed, 4, d->up, 0.0055555557f);
    struct both then[4] = {{middle.x, at->x + way.x}, {high, to->y}, {middle.z, at->z + way.z}, {turn, turn}};
    struct both slower[4] = {{ahead.x * 41.909996f, 0.0f}, {0.0f, 0.0f}, {ahead.z * 41.909996f, 0.0f}, {0.0f, 0.0f}};
    swd_begin_steps(c, then, slower, 4, d->down, 0.0033333334f);
    d->left = 180;
    swd_set_timer(c, dove, (uint32_t)(swd_random(c) * 15 / 32768));
}
static int32_t dove(kr_ctx *c, uint32_t dove, uint32_t message, uint32_t argument) {
    ENTER(0x8c0a93a0u);
    FRAME(212);
    if (message == HOW_LARGE) return sizeof(struct dove);
    struct dove *d = EDIT(struct dove, dove);
    if (message == TICK) {
        fly(c, dove, d);
    } else if (message == BEGIN) {
        d->is.phase = 1;
    } else if (message == TIME_IS_UP && d->is.what == SITS) {
        d->time = 0.0f;
        swd_begin_movement_at(c, dove, 0, 0);
        d->is.what = RISES;
    } else if (message == SPECIAL) {
        if (d->is.what == SITS) fly_to(c, dove, d, (int32_t)argument);
        else SPEND(29);
    }
    return 0;
}
PORT(8c0a93a0) { c->r[0] = (uint32_t)dove(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C0A9940: all of them */
static int frightens(const struct flock *f, uint32_t thing) {
    const struct object *o = VIEW(struct object, thing);
    if (o->kind != A_VEHICLE && (o->kind == A_SHOT || o->kind == A_WEAPON || !(o->flags & TOUCHES_SOMETHING))) return 0;
    return !f->rests || (10.9375f > fabsf(o->at.m[12] - f->is.place.x) - o->radius &&
                         10.9375f > fabsf(o->at.m[14] - f->is.place.z) - o->radius);
}
PORT(8c0a9940) {
    ENTER(0x8c0a9940u);
    FRAME(32);
    uint32_t flock = c->r[4], message = c->r[5];
    struct flock *f = EDIT(struct flock, flock);
    c->r[0] = 0;
    if (message == SPECIAL) {                       /* One has got there. */
        if (++f->is.phase < DOVES) return;
        f->is.what = SITS;
        swd_set_timer(c, flock, 1);
        c->r[0] = 0;
        return;
    }
    if (message != TIME_IS_UP) return;
    EACH_NODE(node, ALL, 118) {
        if (!frightens(f, THING_AT(node))) continue;
        int32_t where = swd_random(c) / 16384 + (uint16_t)f->is.strength + 1;
        if (where > FIRST_PLACE + PLACES - 1) where -= PLACES;
        swd_play(c, VIEW(struct kit, ITS_KIT)->sounds, 3, 0, own_place_address(flock));
        uint32_t there = swd_numbered(c, EXAMPLES, where, 0);
        f->is.strength = (int16_t)where;
        f->is.place = VIEW(struct object, there)->place;
        f->is.what = RISES;
        for (int i = 0; i < DOVES; i++) {
            if (i) SPEND(10);
            swd_send(c, f->doves[i], SPECIAL, (uint32_t)where);
        }
        f->is.phase = 0;
        f->rests = 100;
        c->r[0] = 0;
        return;
    }
    f->rests--;
    swd_set_timer(c, flock, 6);
    c->r[0] = 0;
}
static void make_doves(kr_ctx *c, uint32_t arena) {
    uint32_t flock = swd_make_empty(c, sizeof(struct flock)), example = swd_numbered(c, EXAMPLES, FIRST_PLACE, 0);
    const vector *place = &VIEW(struct object, example)->place;
    struct flock *f = EDIT(struct flock, flock);
    f->is.strength = FIRST_PLACE;
    f->is.method = 0x8C0A9940u;
    f->is.place = *place;
    swd_enter(c, flock);
    swd_set_timer(c, flock, 1);
    for (int i = 0; i < DOVES; i++) {
        if (i) SPEND(81);
        uint32_t dove = swd_make(c, VIEW(struct object, arena)->kit, 15, sizeof(struct dove), WITH_MOVEMENT | WITH_SMOOTH_MOVEMENT);
        struct dove *d = EDIT(struct dove, dove);
        d->is.flags |= IS_TOLD | GONE;
        d->is.method = 0x8C0A93A0u;
        d->is.place = *place;
        d->beside.x = beside(c);
        d->beside.z = beside(c);
        d->is.place.x += d->beside.x;
        d->is.place.z += d->beside.z;
        d->is.full_strength = FIRST_PLACE + 1;
        d->flock = flock;
        d->beats = 1.0f;
        swd_enter(c, dove);
        swd_begin_movement_at(c, dove, 2, 0);
        f->doves[i] = dove;
    }
}

/* ---- the board ------------------------------------------------------------------------------------------------------------------------------------ */

/* 17 rows of 8 fields, four cells wide: whose pawn stands on each, or 0 */
#define BOARD 0x8C21C600u
enum { ROWS = 17, FILES = 8 };
static inline int32_t row_at(float z) { return (whole(z) - 972) / 4; }
static inline int32_t file_at(float x) { return (whole(x) - 1008) / 4; }
static uint8_t *field(int32_t row, int32_t file) { return EDIT(uint8_t, BOARD + (uint32_t)(row * FILES + file)); }
static uint8_t *field_at(const vector *place) { return field(row_at(place->z), file_at(place->x)); }

struct pawn {
    struct object is;                               /* `what`: 1 while it moves; place: where to */
    uint32_t side;                                  /* 1 or 2 */
    vector speed;
    float most;                                     /* It gets faster until it is so fast. */
};
_Static_assert(sizeof(struct pawn) == 188, "a pawn");
enum { A_PAWN = 4 };                                /* a kind of object */
#define PAWN_SPEEDS 0x8C0E93F8u                     /* float[4]: from [1] on, for a move by so many fields */

/* 0x8C0AB220: a crown, which appears where a pawn has beaten another. Who takes it cannot be hurt for half a minute. */
enum { APPEARS, IS_THERE, IS_TAKEN, IS_WORN };
static int32_t crown(kr_ctx *c, uint32_t crown, uint32_t message, uint32_t argument) {
    ENTER(0x8c0ab220u);
    FRAME(24);
    struct object *o = EDIT(struct object, crown);
    if (message == TIME_IS_UP) {
        if (o->what > IS_WORN) {
            SPEND(16);
            return 0;
        }
        if (o->what == APPEARS || o->what == IS_TAKEN) {
            swd_begin_movement(c, crown, 2);        /* It vanishes. */
            return 0;
        }
        if (o->what == IS_WORN) swd_is_touchable_again(c, o->others[0]);
        swd_delete_anywhere(c, crown);
        return -1;
    }
    if (message == REACHED) {
        if (o->what == APPEARS) {
            o->what = IS_THERE;
            o->flags &= ~(uint32_t)GONE;
            swd_begin_movement(c, crown, 1);
        } else if (o->what == IS_TAKEN && !o->phase) {
            swd_delete_anywhere(c, crown);
            return -2;
        } else if (o->what == IS_TAKEN) {
            swd_moves_no_more(c, crown);
            o->flags |= UNSEEN;
            o->what = IS_WORN;
            swd_set_timer(c, crown, 1800);
        }
        return 0;
    }
    if (message != TOUCHES) return 0;
    uint32_t vehicle = VIEW(struct contact, argument)->other;
    const struct object *v = VIEW(struct object, vehicle);
    if (v->kind != A_VEHICLE || v->flags & FROZEN) return 0;
    swd_end_power(c, vehicle);
    swd_set_glow(c, 2, swd_picture_of(c, crown));
    o->others[0] = vehicle;
    swd_is_untouchable(c, vehicle);
    o->what = IS_TAKEN;
    o->phase = 1;
    o->flags |= GONE;
    if (v->number < 0) swd_flash(c, place_address(crown), 0x20FF00FFu);
    swd_sparks(c, vehicle + 32u, SPARKS_FLY, 75, 16, 1);
    swd_set_timer(c, crown, 1);
    return 0;
}
PORT(8c0ab220) { c->r[0] = (uint32_t)crown(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C0AB480: or a weapon, if both were fast */
static uint32_t drop_weapon(kr_ctx *c, uint32_t object) {
    ENTER(0x8c0ab480u);
    FRAME(16);
    if (swd_all_lie_there(LIES_THERE)) return 0;
    uint32_t which = swd_next_to_drop(c, (uint32_t)(swd_random(c) * DROPPED_KINDS / 32768), LIES_THERE, 9);
    uint32_t weapon = swd_put_weapon(c, which + FIRST_DROPPED, swd_at(object));
    if (weapon) EDIT(struct found, weapon)->jumps = 2;
    *EDIT(int8_t, LIES_THERE + which) = 1;
    return 1;
}
PORT(8c0ab480) { c->r[0] = drop_weapon(c, c->r[4]); }

/* 0x8C0AB540: a pawn. It goes along a row or a file, slows down before the field it goes to, and stays there. */
static void move_pawn(kr_ctx *c, uint32_t pawn, struct pawn *p) {
    int sideways = p->speed.x != 0.0f;
    vector *at = swd_at(pawn);
    float *speed = sideways ? &p->speed.x : &p->speed.z;
    float *where = sideways ? &at->x : &at->z;
    *where += *speed;
    float away = fabsf(*where - (sideways ? p->is.place.x : p->is.place.z));
    if ((sideways ? 0.9375f : 0.3125f) > away) {
        if (!(0.078125f > away)) {
            if (!sideways) SPEND(70);
            *speed -= 0.0625f * *speed;
            return;
        }
        *at = p->is.place;
        *field_at(at) = (uint8_t)p->side;
        p->is.what = 0;
        *speed = 0.0f;
        swd_is_not_told(c, pawn);
        swd_stop_sound(c, p->is.sound);
        p->is.sound = 0;
    } else if (*speed > 0.0f) {
        if (!sideways) SPEND(145);
        float faster = (sideways ? 0.0023283332f : 0.0011641666f) + *speed;
        if (!(p->most > faster)) SPEND(22);
        *speed = p->most > faster ? faster : p->most;
    } else {
        float faster = *speed - (sideways ? 0.0023283332f : 0.0011641666f);
        *speed = faster > p->most ? faster : p->most;
    }
}
/* How many fields it goes that way: the more, the faster it was hit, as long as there are any. */
static int32_t fields_for(float speed, int32_t from, int32_t last) {
    float fast = fabsf(speed);
    int32_t by = fast > 0.13969998f ? fast > 0.18626663f ? 3 : 2 : 1;
    if (0.0f > speed) by = -by;
    return from + by < 0 ? -from : from + by > last ? last - from : by;
}
static void push_pawn(kr_ctx *c, uint32_t pawn, struct pawn *p, const struct contact *t) {
    const struct vehicle *v = VIEW(struct vehicle, t->other);
    const vector *at = swd_at(pawn);
    if (p->is.what) {                               /* It moves already, and pushes the vehicle away. */
        vector away = {v->is.at.m[12] - at->x, -0.3125f, v->is.at.m[14] - at->z};
        swd_direction(c, &away, &away);
        away = (vector){away.x * 0.0625f, away.y * 0.0625f, away.z * 0.0625f};
        swd_push_in_world(c, t->other, &away, PLACE_IN(&v->is.at));
        return;
    }
    int32_t file = file_at(p->is.place.x), row = row_at(p->is.place.z);
    vector hit;
    uint32_t touch = IN_FRAME(0);
    swd_find_touch_of_other(c, pawn, t, touch);
    swd_place(c, &v->is.at, &VIEW(struct touch, touch)->place, &hit);
    /* Only away from where it was hit, and not to one of its own side */
    float x = 0.0f, z = 0.0f;
    if (v->speed.x > 0.0f && !(hit.x > at->x) && file < FILES - 1 && *field(row, file + 1) != p->side) x = v->speed.x;
    else if (0.0f > v->speed.x && !(at->x > hit.x) && file > 0 && *field(row, file - 1) != p->side) x = v->speed.x;
    if (v->speed.z > 0.0f && !(hit.z > at->z) && row < ROWS - 1 && *field(row + 1, file) != p->side) z = v->speed.z;
    else if (0.0f > v->speed.z && !(at->z > hit.z) && row > 0 && *field(row - 1, file) != p->side) z = v->speed.z;
    int sideways = fabsf(x) > fabsf(z) && fabsf(x) > 0.046566658f;
    if (!sideways && !(fabsf(z) > 0.046566658f)) {
        SPEND(11);
        return;
    }
    int32_t by = sideways ? fields_for(x, file, FILES - 1) : fields_for(z, row, ROWS - 1);
    float most = *VIEW(float, PAWN_SPEEDS + 4u * (uint32_t)(by < 0 ? -by : by));
    p->most = by < 0 ? -most : most;
    if (sideways) {
        p->speed.x = p->most;
        p->is.place.x = (float)by * 4.0f + at->x;
    } else {
        p->speed.z = p->most;
        p->is.place.z = (float)by * 4.0f + at->z;
    }
    *field(row, file) = 0;
    swd_is_told_now(c, pawn);
    p->is.what = 1;
    p->is.sound = (uint8_t)swd_play(c, SOUNDS_OF(pawn), 1, KEPT, place_address(pawn));
}
static int32_t pawns_meet(kr_ctx *c, uint32_t pawn, struct pawn *p, uint32_t other) {
    const struct pawn *q = VIEW(struct pawn, other);
    if (p->side == q->side || !((p->is.what ^ q->is.what) & 1)) {
        if (!(p->is.what | q->is.what)) return 0;
    } else if ((0.09778999f > fabsf(p->most) && 0.09778999f > q->most) || !drop_weapon(c, pawn)) {
        uint32_t stands = p->is.what ? other : pawn, object = swd_make(c, p->is.kit, 16, sizeof(struct object), WITH_MOVEMENT);
        struct object *o = EDIT(struct object, object);
        const vector *at = swd_at(stands);
        o->flags |= IS_TOLD | GONE | MOVES;
        o->method = 0x8C0AB220u;
        o->place = *at;
        o->place.y = swd_height_at(c, o->place.x, o->place.z);
        swd_enter(c, object);
        *field_at(at) = (uint8_t)p->side;
        swd_begin_movement(c, object, 0);
        swd_set_timer(c, object, 300);
    }
    swd_is_not_told(c, pawn);
    swd_is_not_told(c, other);
    swd_leave_wreck(c, pawn);
    swd_leave_wreck(c, other);
    return -2;
}
static int32_t pawn(kr_ctx *c, uint32_t pawn, uint32_t message, uint32_t argument) {
    ENTER(0x8c0ab540u);
    FRAME(168);
    struct pawn *p = message == HOW_LARGE ? NULL : EDIT(struct pawn, pawn);
    switch (message) {
    case TICK:
        move_pawn(c, pawn, p);
        break;
    case BEGIN:
        p->side = p->is.number > 86 ? 2 : 1;
        *field_at(&p->is.place) = (uint8_t)p->side;
        break;
    case TOUCHES: {
        const struct contact *t = VIEW(struct contact, argument);
        const struct object *other = VIEW(struct object, t->other);
        if (other->kind == A_VEHICLE) {
            push_pawn(c, pawn, p, t);
        } else if (other->kind == A_PAWN && ((uint16_t)(other->number - 70) <= 7 || (uint16_t)(other->number - 87) <= 7)) {
            return pawns_meet(c, pawn, p, t->other);
        } else if (other->kind == A_SHOT) {
            swd_hurt(c, pawn, (uint16_t)other->strength);
        }
        break;
    }
    case END:
        swd_stop_sound(c, p->is.sound);
        break;
    case HOW_LARGE:
        return sizeof(struct pawn);
    case WRECKED:
        if (!argument) break;
        *field_at(swd_at(pawn)) = 0;
        swd_delete_anywhere(c, pawn);
        return -1;
    }
    return 0;
}
PORT(8c0ab540) { c->r[0] = (uint32_t)pawn(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C0A9B00: the arena itself */
PORT(8c0a9b00) {
    ENTER(0x8c0a9b00u);
    FRAME(56);
    uint32_t arena = c->r[4], message = c->r[5];
    if (message == MAKE) {
        ENTER(0x8c0cd3d4u);                         /* It is cleared byte by byte. */
        for (int i = 1; i < ROWS * FILES; i++) SPEND(5);
        memset(kr_port_edit(BOARD, ROWS * FILES), 0, ROWS * FILES);
    } else if (message == TAKEN) {
        if ((uint8_t)(VIEW(struct object, arena)->what - FIRST_DROPPED) >= DROPPED_KINDS) SPEND(19);
        swd_weapon_is_taken(arena, c->r[6], LIES_THERE);
    } else {
        if (message == BEGIN) {
            make_doves(c, arena);
            memset(kr_port_edit(LIES_THERE, DROPPED_KINDS), 0, DROPPED_KINDS);
        }
        swd_usual_arena(c, arena, message);
    }
    c->r[0] = 0;
}

/* ---- stations ------------------------------------------------------------------------------------------------------------------------------------------ */

/* 0x8C0A9D60: numbers 81 to 83 give energy, 84 to 86 shield. */
static int32_t gazebo(kr_ctx *c, uint32_t station, uint32_t message, uint32_t argument) {
    ENTER(0x8c0a9d60u);
    FRAME(24);
    static const struct station_costs costs = {.same = 34, .burst = 20, .used = 20, .other = 26};
    int16_t number = message == HOW_LARGE ? 0 : VIEW(struct object, station)->number;
    uint32_t energy = number <= 83;
    if (message != BEGIN) return swd_usual_station(c, station, message, argument, energy, 0, costs);
    if (!swd_begin_station(c, station, energy)) {
        for (uint32_t part = VIEW(struct object, station)->child; part;) {
            struct object *p = EDIT(struct object, part);
            if (p->number == 1 || p->number == 2) p->flags |= UNSEEN | GONE;
            part = p->sibling;
            if (part) SPEND(13);
        }
    } else if (number < 81 || number > 86) {
        SPEND(24);
    } else {
        swd_hide_signs(c, station, energy ? 2 : 1, 0, 43);
        swd_look_full(c, station);
    }
    return 0;
}
PORT(8c0a9d60) { c->r[0] = (uint32_t)gazebo(c, c->r[4], c->r[5], c->r[6]); }

/* ---- gates --------------------------------------------------------------------------------------------------------------------------------------------- */

/* Five gates, 65 to 69. Two of them are open at a time. An open one has a light (others[1]), and place.x is where it leads. */
enum { FIRST_GATE = 65, GATES = 5, OPEN_LIGHT = 2, CLOSING_LIGHT = 3, IS_OPEN = BOUNDS_HANG_ON, HAS_FALLEN = TOUCHES_SOMETHING };
static void take_light(kr_ctx *c, uint32_t light) {
    swd_is_not_told(c, light);
    swd_take_off(c, light);
    swd_delete(c, light);
}
static void close_light(kr_ctx *c, uint32_t gate, uint32_t flags) {
    struct object *g = EDIT(struct object, gate);
    uint32_t piece = swd_mark_on(c, gate, THE_WAY_IN);
    uint32_t light = piece ? swd_make(c, g->kit, 12, sizeof(struct object), WITH_MOVEMENT) : 0;
    if (!light) return;
    struct object *l = EDIT(struct object, light);
    l->number = CLOSING_LIGHT;
    l->flags |= flags;
    swd_hang_on_piece(c, gate, piece, light);
    g->others[1] = light;
    swd_begin_movement(c, light, 0);
    swd_moves_now(c, light);
    l->method = A_LIGHT;
}

/* 0x8C0AA320 and 0x8C0AA360 */
PORT(8c0aa320) {
    ENTER(0x8c0aa320u);
    FRAME(4);
    if (c->r[5] == TICK) {
        struct object *l = EDIT(struct object, c->r[4]);
        l->angles.y = swd_turned(l->angles.y + 273.0f);
        swd_turn_in_place(c, c->r[4]);
    }
    c->r[0] = 0;
}
static void open_gate(kr_ctx *c, uint32_t gate, int32_t to) {
    ENTER(0x8c0aa360u);
    FRAME(88);
    struct object *g = EDIT(struct object, gate);
    uint32_t piece = swd_mark_on(c, gate, THE_WAY_IN);
    uint32_t light = piece ? swd_make(c, g->kit, 13, sizeof(struct object), WITH_MOVEMENT) : 0;
    if (light) {
        struct object *l = EDIT(struct object, light);
        l->number = OPEN_LIGHT;
        l->flags |= GONE;
        swd_hang_on_piece(c, gate, piece, light);
        g->others[1] = light;
        l->method = 0x8C0AA320u;
        swd_is_told_now(c, light);
        swd_begin_movement(c, light, 0);
        swd_moves_now(c, light);
    }
    g->flags |= IS_OPEN;
    g->place.x = (float)to;
}
PORT(8c0aa360) { open_gate(c, c->r[4], (int32_t)c->r[5]); }

/* 0x8C0A9FC0: who goes through: a struct passage (arenas.h) with the other gate's number */
enum { GOES_IN, IS_AWAY, GATE_CLOSES, COMES_OUT };
static int32_t through_gate(kr_ctx *c, uint32_t passage, uint32_t message) {
    ENTER(0x8c0a9fc0u);
    FRAME(88);
    struct object *o = EDIT(struct object, passage);
    uint32_t vehicle = o->others[0];
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    if (message == TICK) {
        if (o->what == GOES_IN) swd_turn_towards(c, &v->is, &o->at);
        vector *at = swd_at(vehicle);
        at->x += v->speed.x;
        at->y += v->speed.y;
        at->z += v->speed.z;
        return 0;
    }
    if (message != TIME_IS_UP) return 0;
    switch (o->what++) {
    case GOES_IN:
        if (v->is.number < 0) swd_flash(c, place_address(vehicle), 0x02800080u);
        swd_put_in_place(c, vehicle);
        if (v->camera && o->others[1]) {
            struct object *there = EDIT(struct object, o->others[1]);
            there->what = 90;
            there->strength = 256;
            swd_fly_to(c, v->camera, o->others[1], 181, 1);
        }
        v->is.flags |= UNSEEN;
        swd_is_not_told(c, passage);
        swd_set_timer(c, passage, 161);
        return 0;
    case IS_AWAY: {
        uint32_t gate = swd_numbered_in_tree(c, o->number);
        if (gate) {
            struct object *g = EDIT(struct object, gate);
            if (g->others[1] && VIEW(struct object, g->others[1])->number == OPEN_LIGHT) {
                take_light(c, g->others[1]);
                close_light(c, gate, 0);
            }
            g->what = 2;
        }
        swd_set_timer(c, passage, 20);
        return 0;
    }
    case GATE_CLOSES: {
        const float *ahead = &v->is.at.m[8];
        if (v->is.number < 0) swd_flash(c, place_address(vehicle), 0x10800080u);
        v->is.flags &= ~(uint32_t)UNSEEN;
        v->speed = (vector){ahead[0] * 0.20954996f, ahead[1] * 0.20954996f, ahead[2] * 0.20954996f};
        swd_set_volume(c, swd_play(c, *VIEW(uint32_t, SOUNDS), 26, 0, place_address(vehicle)), 1.5f);
        swd_is_told_now(c, passage);
        swd_set_timer(c, passage, 61);
        return 0;
    }
    case COMES_OUT:
        swd_camera_is_back(c, v->camera);
        swd_is_free_again(c, vehicle);
        swd_delete(c, passage);
        return -1;
    }
    SPEND(19);
    return 0;
}
PORT(8c0a9fc0) { c->r[0] = (uint32_t)through_gate(c, c->r[4], c->r[5]); }
static void goes_through(kr_ctx *c, uint32_t gate, struct object *g, uint32_t vehicle) {
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    uint32_t passage = swd_make_empty(c, sizeof(struct object));
    struct object *p = EDIT(struct object, passage);
    int32_t to = whole(g->place.x);
    g->flags &= ~(uint32_t)IS_OPEN;
    p->method = 0x8C0A9FC0u;
    p->others[0] = vehicle;
    p->number = (int16_t)to;
    p->what = GOES_IN;
    uint32_t holder = swd_holder(c, gate);
    swd_is_told_now(c, passage);
    swd_set_volume(c, v->is.sound, 0.0f);
    v->is.flags = (v->is.flags & ~(uint32_t)UNSEEN) | FROZEN | ON_ITS_WAY | GONE;
    uint32_t exit = swd_numbered_in_tree(c, to), piece = exit ? swd_mark_on(c, exit, THE_WAY_IN) : 0;
    if (piece) {
        struct object *e = EDIT(struct object, exit);
        e->flags &= ~(uint32_t)IS_OPEN;
        swd_sound_of_passage(c, vehicle);
        if (v->is.number < 0) swd_light_up_once(c, vehicle, 0x02FF00FFu);
        swd_comes_out_at(c, vehicle, exit, piece);
        vector in = swd_way_in(c, gate, holder);
        swd_goes_into(c, passage, &in, to + 447);
        if (!e->what) {
            e->what = 1;
            swd_set_timer(c, exit, 98);
        }
    }
    swd_passes(c, passage);
    uint32_t light = g->others[1];
    if (!light || VIEW(struct object, light)->number != OPEN_LIGHT) return;
    g->others[1] = 0;
    take_light(c, light);
    close_light(c, gate, GONE);
    g->flags &= ~(uint32_t)IS_OPEN;
    g->what = 1;
    swd_set_timer(c, gate, 94);
}
/* One gate that stands, and a second one: the next ones from a random one on. Neighbours of the first and the third are never open
 * together with them, but for the last and the first. */
static uint32_t other_gate(kr_ctx *c, int32_t first, int32_t *number) {
    int32_t gate = first - FIRST_GATE, many = gate == 4 ? 4 : 3, skip = gate == 0 || gate == 2 ? 2 : 1;
    int32_t by = many == 4 ? swd_random(c) / 8192 : swd_random(c) * 3 / 32768;
    for (int32_t i = 0; i < many; i++) {
        if (i) SPEND(many == 4 ? 55 : skip == 2 ? 38 : 39);
        int32_t other = first + by + skip;
        if (other > FIRST_GATE + GATES - 1) other -= GATES;
        uint32_t object = swd_numbered_in_tree(c, other);
        if (!(VIEW(struct object, object)->flags & HAS_FALLEN)) {
            *number = other;
            return object;
        }
        by = by + 1 < many ? by + 1 : 0;
    }
    return 0;
}
static void open_two(kr_ctx *c) {
    int32_t first = swd_random(c) * GATES / 32768 + FIRST_GATE, second = 0;
    for (int32_t i = 0; i < GATES; i++) {
        if (i) SPEND(339);
        uint32_t one = swd_numbered_in_tree(c, first);
        uint32_t other = VIEW(struct object, one)->flags & HAS_FALLEN ? 0 : other_gate(c, first, &second);
        if (other) {
            open_gate(c, one, second);
            open_gate(c, other, first);
            return;
        }
        first = first + 1 > FIRST_GATE + GATES - 1 ? FIRST_GATE : first + 1;
    }
}
static void gate_falls(kr_ctx *c, uint32_t gate, struct object *g) {
    g->flags |= HAS_FALLEN;
    if (!(g->flags & IS_OPEN)) {
        SPEND(60);
        return;
    }
    int32_t to = whole(g->place.x);
    g->flags &= ~(uint32_t)IS_OPEN;
    uint32_t light = g->others[1];
    if (light && VIEW(struct object, light)->number == OPEN_LIGHT) {
        g->others[1] = 0;
        take_light(c, light);
        g->what = 1;
        swd_set_timer(c, gate, 94);
    }
    uint32_t exit = swd_numbered_in_tree(c, to);
    struct object *e = exit ? EDIT(struct object, exit) : NULL;
    if (!e) {
        SPEND(103);
    } else if (!(e->flags & IS_OPEN)) {
        SPEND(107);
    } else {
        e->flags &= ~(uint32_t)IS_OPEN;
        if (!e->others[1]) {
            SPEND(114);
            return;
        }
        take_light(c, e->others[1]);
        e->others[1] = 0;
    }
}
PORT(8c0aa420) {
    ENTER(0x8c0aa420u);
    FRAME(248);
    uint32_t gate = c->r[4], argument = c->r[6];
    struct object *g = EDIT(struct object, gate);
    switch (c->r[5]) {
    case BEGIN:
        for (uint32_t part = g->child; part;) {
            struct object *p = EDIT(struct object, part);
            if (p->number) p->kind = A_WEAPON;
            part = p->sibling;
            if (part) SPEND(11);
        }
        if (g->number == FIRST_GATE) swd_set_timer(c, gate, 180);
        g->flags &= ~(uint32_t)IS_OPEN;
        break;
    case TIME_IS_UP:
        if (g->what == 1) {
            g->what = 0;
            swd_set_timer(c, gate, 300);
        } else if (g->what) {
            SPEND(18);
        } else {
            open_two(c);
        }
        break;
    case TOUCHES: {
        const struct contact *t = VIEW(struct contact, argument);
        const struct object *other = VIEW(struct object, t->other);
        if (swd_is_zone(t->bounds)) {
            if (other->kind == A_VEHICLE && !(other->flags & FROZEN)) goes_through(c, gate, g, t->other);
        } else if (other->kind == A_SHOT) {
            swd_hurt(c, t->part, (uint16_t)other->strength);
        } else {
            SPEND(19);
        }
        break;
    }
    case HURT:
        swd_hurt(c, gate, argument);
        break;
    case WRECKED:
        if (argument) SPEND(53);
        else gate_falls(c, gate, g);
        break;
    }
    c->r[0] = 0;
}

/* ---- statues with a ball ----------------------------------------------------------------------------------------------------------------------------------- */

struct ball {
    struct object is;                               /* `what`: 1 once it rolls; `phase`: 1 if it goes along the x axis */
    vector speed;
    float turns;                                    /* in 65,536ths of a turn */
};
_Static_assert(sizeof(struct ball) == 184, "a ball");
/* 0x8C0AAD00 */
static void burst_ball(kr_ctx *c, uint32_t ball) {
    ENTER(0x8c0aad00u);
    FRAME(28);
    const struct object *b = VIEW(struct object, ball);
    uint32_t light = swd_make(c, b->kit, 14, sizeof(struct object), WITH_MOVEMENT), place = place_address(ball);
    struct object *l = EDIT(struct object, light);
    l->flags |= GONE | MOVES;
    l->method = A_LIGHT;
    l->place = *swd_at(ball);
    swd_enter(c, light);
    swd_flash(c, place, 0x20800000u);
    swd_play(c, *VIEW(uint32_t, SOUNDS), 53, 0, place);
    swd_play(c, *VIEW(uint32_t, SOUNDS), 51, 0, place);
    ON_STACK(4) swd_sparks(c, light + 32u, SPARKS_FLY, 80, 16, 1);
    swd_effect_as_large(c, place, 100, b->bounds);
    swd_delete_anywhere(c, ball);
}
PORT(8c0aad00) { burst_ball(c, c->r[4]); }
/* 0x8C0AADE0: rolls ever faster until it meets somebody, whose engine stalls. */
static void roll(kr_ctx *c, uint32_t ball, struct ball *b) {
    if (b->is.what > 1) return;
    vector *at = swd_at(ball);
    at->x += b->speed.x;
    at->y += b->speed.y;
    at->z += b->speed.z;
    b->is.angles.x = swd_turned(b->is.angles.x + b->turns);
    swd_turn_in_place(c, ball);
    if (!b->is.what) b->speed.y += 0.0024414062f;
    float ground = swd_height_under(c, ball, at, NULL, NULL);
    if (at->y - (ground - b->is.radius) > 0.0f) {
        if (!b->is.what) {
            b->is.what = 1;
            b->is.sound = (uint8_t)swd_play(c, SOUNDS_OF(ball), 2, FOLLOWS, place_address(ball));
        }
        b->speed.y = 0.0f;
        b->turns = (b->turns > 0.0f ? -18.204445f : 18.204445f) + b->turns;
        at->y = ground - b->is.radius;
    } else {
        if (b->turns > 0.0f) b->turns = 728.1778f > 18.512995f + b->turns ? 18.512995f + b->turns : 728.1778f;
        else b->turns = b->turns - 18.512995f > -728.1778f ? b->turns - 18.512995f : -728.1778f;
        if (b->is.what) at->y = ground - b->is.radius;
    }
    float speed = (b->turns + b->turns) * b->is.radius * 4.79369e-05f;
    if (b->is.phase) b->speed.x = speed;
    else b->speed.z = speed;
}
static int32_t ball(kr_ctx *c, uint32_t ball, uint32_t message, uint32_t argument) {
    ENTER(0x8c0aade0u);
    FRAME(40);
    struct ball *b = EDIT(struct ball, ball);
    switch (message) {
    case TICK:
        roll(c, ball, b);
        break;
    case TOUCHES: {
        uint32_t other = VIEW(struct contact, argument)->other;
        const struct object *o = VIEW(struct object, other);
        int is_somebody = o->kind == A_VEHICLE && !(o->flags & FROZEN);
        if (is_somebody) swd_stall(c, other);
        if (is_somebody || (o->kind != A_SHOT && o->kind != A_WEAPON && o->flags & TOUCHES_SOMETHING)) {
            burst_ball(c, ball);
            return -1;
        }
        if (o->kind == A_SHOT) swd_hurt(c, ball, (uint16_t)o->strength);
        break;
    }
    case END:
        swd_stop_sound(c, b->is.sound);
        break;
    case HURT:
        swd_hurt(c, ball, argument);
        break;
    case WRECKED:
        if (!argument) break;
        swd_delete_anywhere(c, ball);
        return -1;
    }
    return 0;
}
PORT(8c0aade0) { c->r[0] = (uint32_t)ball(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C0AB0A0: the statue. When it falls, its part 1 is the ball. */
PORT(8c0ab0a0) {
    ENTER(0x8c0ab0a0u);
    FRAME(16);
    uint32_t statue = c->r[4], message = c->r[5], argument = c->r[6];
    const struct object *s = VIEW(struct object, statue);
    if (message == WRECKED && !argument) {
        uint32_t part = swd_part(c, statue, 1);
        if (part) {
            const matrix *world = VIEW(matrix, swd_in_world(c, part));
            EDIT(struct object, part)->angles.y = s->angles.y;
            swd_take_off(c, part);
            uint32_t ball = swd_resize(c, part, sizeof(struct ball));
            struct ball *b = EDIT(struct ball, ball);
            swd_copy_blocks(c, &b->is.at, world, 4);
            b->is.flags |= TOUCHES_SOMETHING | IS_TOLD | MOVES;
            b->is.method = 0x8C0AADE0u;
            b->is.phase = !(fabsf(s->at.m[10]) > 0.5f);
            b->speed = (vector){s->at.m[8] * 0.20954996f, 0.0f, s->at.m[10] * 0.20954996f};
            b->turns = -728.1778f;
            swd_enter_lists(c, ball);
        }
    } else if (message == BEGIN) {
        uint32_t part = swd_part(c, statue, 2);
        if (part) EDIT(struct object, part)->flags |= FACES_US_AS_IT_IS;
    } else {
        swd_usual_target(c, statue, message, argument);
    }
    c->r[0] = 0;
}

/* ---- and more -------------------------------------------------------------------------------------------------------------------------------------------- */

/* 0x8C0ABEC0: the throne, which throws whoever is before it up and away */
PORT(8c0abec0) {
    ENTER(0x8c0abec0u);
    FRAME(16);
    uint32_t throne = c->r[4], message = c->r[5], argument = c->r[6];
    struct object *o = EDIT(struct object, throne);
    const struct contact *t = message == TOUCHES ? VIEW(struct contact, argument) : NULL;
    if (t && swd_is_zone(t->bounds)) {
        struct vehicle *v = EDIT(struct vehicle, t->other);
        if (v->is.kind == A_VEHICLE && !(v->is.flags & FROZEN)) {
            v->speed.x = o->at.m[8] * 0.13969998f + v->speed.x;
            v->speed.y = v->speed.y + -0.16298331f;
            v->speed.z = o->at.m[10] * 0.13969998f + v->speed.z;
            if (!o->phase && v->is.number < 0) {
                swd_set_timer(c, throne, 60);
                o->phase = 1;
                swd_flash(c, place_address(t->other), 0x02800080u);
            }
            swd_play(c, *VIEW(uint32_t, SOUNDS), 25, 0, place_address(t->other));
        }
    } else if (message == TIME_IS_UP) {
        o->phase = 0;
    } else {
        swd_usual_target(c, throne, message, argument);
    }
    c->r[0] = 0;
}

/* 0x8C0AC020: balustrades */
PORT(8c0ac020) {
    ENTER(0x8c0ac020u);
    FRAME(4);
    c->r[0] = (uint32_t)swd_usual_wall(c, c->r[4], c->r[5], c->r[6]);
}
