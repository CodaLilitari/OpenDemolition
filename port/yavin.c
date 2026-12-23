/* OpenDemolition's port: Yavin 4: rain, a temple with two entries, towers that burst with a wave of fire, a Sith lord who rushes out of one
 * side of the temple when somebody comes, and a golden orb. Who takes that cannot be hurt for half a minute, but a boulder comes after it.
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

/* ---- rain --------------------------------------------------------------------------------------------------------------------------------- */

/* 0x8C0A38C0: drops in a cube before the camera, as the snow on Hoth is. They fall ten times faster, and lean the way one sees them fall. */
enum { DROPS = 64 };
static void fall(kr_ctx *c, uint32_t rain, float ticks) {
    const float *camera = VIEW(matrix, CAMERA)->m;
    vector *at = swd_at(rain);
    vector to = {4.0f * camera[8] + camera[12], 4.0f * camera[9] + camera[13], 4.0f * camera[10] + camera[14]};
    vector by = {ticks * 0.023283329f + (at->x - to.x), ticks * 0.11641665f + (at->y - to.y), at->z - to.z};
    vector seen = {by.x / ticks, by.y / ticks, by.z / ticks}, angles;
    matrix leaning;
    swd_turn(c, VIEW(matrix, VIEW_MATRIX), &seen, &seen);
    *at = to;
    angles.x = (float)swd_angle(c, seen.z, seen.y);
    angles.y = 0.0f;
    angles.z = (float)-swd_angle(c, seen.x, seen.y);
    swd_turn_by_angles(c, &angles, &leaning);
    uint32_t drop = VIEW(struct object, rain)->child;
    if (!drop) SPEND(110);
    while (drop) {
        vector *d = swd_at(drop);
        swd_copy_turn(c, &EDIT(struct object, drop)->at, &leaning, 6, 14);
        d->x = swd_remainder(c, d->x + by.x + 6.0f, 4.0f) - 2.0f;
        d->y = swd_remainder(c, d->y + by.y + 6.0f, 4.0f) - 2.0f;
        d->z = swd_remainder(c, d->z + by.z + 6.0f, 4.0f) - 2.0f;
        drop = VIEW(struct object, drop)->sibling;
        if (drop) SPEND(56);
    }
}
static float somewhere(kr_ctx *c) {
    int32_t random = swd_random(c);
    return (float)(int16_t)(random + random) * 0.00012207031f;
}
PORT(8c0a38c0) {
    ENTER(0x8c0a38c0u);
    FRAME(152);
    uint32_t rain = c->r[4], message = c->r[5], ticks = c->r[6];
    if (message == TICK) {
        if (ticks) fall(c, rain, (float)(int32_t)ticks);
        else SPEND(12);
    } else if (message == BEGIN) {
        EDIT(struct object, rain)->flags |= IS_TOLD | GONE;
        for (int i = 0; i < DROPS; i++) {
            if (i) SPEND(47);
            uint32_t drop = swd_make(c, ITS_KIT, 0, sizeof(struct object), 0);
            struct object *d = EDIT(struct object, drop);
            d->flags |= FACES_US | FACES_US_AS_IT_IS;
            d->place.x = somewhere(c);
            d->place.y = somewhere(c);
            d->place.z = somewhere(c);
            swd_put_in_place(c, drop);
            swd_hang_last(c, rain, drop);
        }
    }
    c->r[0] = 0;
}

/* 0x8C0A3B40: the arena itself */
PORT(8c0a3b40) {
    ENTER(0x8c0a3b40u);
    FRAME(8);
    uint32_t arena = c->r[4], message = c->r[5];
    if (message == MAKE) {
        swd_set_water(c, 3.125f, 32767.0f);
    } else if (message == IS_DRAWN) {
        swd_draw_water(c);
    } else {
        if (message == BEGIN && MODE <= 5) {
            uint32_t rain = swd_make_empty(c, sizeof(struct object));
            EDIT(struct object, rain)->method = 0x8C0A38C0u;
            swd_enter(c, rain);
        }
        swd_usual_arena(c, arena, message);
    }
    c->r[0] = 0;
}

/* ---- the temple ------------------------------------------------------------------------------------------------------------------------------ */

static const struct passes THROUGH_THE_TEMPLE = {
    .method = 0x8c0a3e80u, .flight = 181, .unseen = 181, .speed = 0.20954996f, .volume = 1.5f, .comes_out = 61
};
PORT(8c0a3e80) { c->r[0] = (uint32_t)swd_pass(c, &THROUGH_THE_TEMPLE, c->r[4], c->r[5]); }
PORT(8c0a4100) {
    ENTER(0x8c0a4100u);
    FRAME(228);
    swd_two_gates(c, c->r[4], c->r[5], c->r[6], &THROUGH_THE_TEMPLE, 81, 512, 0);
    c->r[0] = 0;
}

/* 0x8C0A3C40: the stations: number 129 gives energy, 130 shield. */
static int32_t station(kr_ctx *c, uint32_t station, uint32_t message, uint32_t argument) {
    ENTER(0x8c0a3c40u);
    FRAME(24);
    static const struct station_costs costs = {.same = 34, .burst = 20, .used = 20, .other = 26};
    int16_t number = message == HOW_LARGE ? 0 : VIEW(struct object, station)->number;
    if (message != BEGIN) return swd_usual_station(c, station, message, argument, number == 129, 1, costs);
    if (swd_begin_station(c, station, number == 129) && (number == 129 || number == 130)) {
        swd_hide_signs(c, station, number == 129 ? 2 : 1, 0, 50);
        swd_look_full(c, station);
    }
    return 0;
}
PORT(8c0a3c40) { c->r[0] = (uint32_t)station(c, c->r[4], c->r[5], c->r[6]); }

/* ---- the Sith lord --------------------------------------------------------------------------------------------------------------------------- */

/* 0x8C0A44E0: what comes out of him when he is struck down. It hunts the nearest one, and vanishes when it has gone through somebody. */
struct ghost {
    struct object is;                               /* `what`: seconds */
    uint32_t target;
    vector flies;
};
_Static_assert(sizeof(struct ghost) == 184, "a ghost");
static void haunt(kr_ctx *c, uint32_t ghost, struct ghost *g) {
    const float *ahead = &g->is.at.m[8], fast = 0.2328333f;
    vector to = VIEW(struct object, g->target)->place, *at = swd_at(ghost), *v = &g->flies;
    to.y -= 0.3125f;
    swd_place_back(c, &g->is.at, &to, &to);
    swd_turn_a_little(c, &g->is.at, within(-to.y * 0.5f / to.z, 0.125f), to.x > 0.0f ? 0.125f : -0.125f, 0.0f);
    v->x += within((ahead[0] * fast - v->x) * 0.0625f, 0.0625f);
    v->y = (ahead[1] * fast - v->y) * 0.125f + v->y;
    v->z += within((ahead[2] * fast - v->z) * 0.0625f, 0.0625f);
    at->x += v->x;
    at->y += v->y;
    at->z += v->z;
    uint32_t tick = *VIEW(uint32_t, FRAMES) - g->is.phase;
    if (!(tick & 31)) swd_straighten(c, &g->is.at);
    if (tick & 3) return;
    uint32_t trail = swd_make(c, g->is.kit, 14, sizeof(struct object), WITH_MOVEMENT);
    struct object *t = EDIT(struct object, trail);
    t->flags = GONE | MOVES;
    swd_copy_blocks(c, &t->at, &g->is.at, 4);
    t->method = A_LIGHT;
    swd_enter_lists(c, trail);
}
static int32_t ghost(kr_ctx *c, uint32_t ghost, uint32_t message, uint32_t argument) {
    ENTER(0x8c0a44e0u);
    FRAME(44);
    struct ghost *g = EDIT(struct ghost, ghost);
    if (message == TICK) {
        haunt(c, ghost, g);
    } else if (message == TIME_IS_UP) {
        g->is.what++;
        if (g->is.what == 1) {
            g->target = swd_nearest_enemy(c, swd_at(ghost), 0);
        } else if (g->is.what == 6) {
            swd_delete_anywhere(c, ghost);
            return -1;
        }
        swd_set_timer(c, ghost, 60);
        swd_play(c, SOUNDS_OF(ghost), 2, 0, place_address(ghost));
    } else if (message == TOUCHES) {
        uint32_t other = VIEW(struct contact, argument)->other;
        if (VIEW(struct object, other)->kind != A_VEHICLE) return 0;
        swd_play(c, SOUNDS_OF(ghost), 5, 0, place_address(ghost));
        swd_flash(c, place_address(ghost), 0x08008000u);
        vector push = {g->flies.x * 0.5f, g->flies.y * 0.5f, g->flies.z * 0.5f};
        swd_push_in_world(c, other, &push, PLACE_IN(&g->is.at));
        g->is.flags |= GONE;
        g->is.place.y -= 15.625f;                   /* From now on it goes straight up. */
        g->target = ghost;
    }
    return 0;
}
PORT(8c0a44e0) { c->r[0] = (uint32_t)ghost(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C0A4800: there are two of him, with an odd number and the next, on both sides of the way. They rush towards each other. */
struct sith {
    struct object is;                               /* `what`: below; `phase`: 1 for the one that has seen somebody; place: .x and .y
                                                     * are where on the z axis he turns back, and where he began, .z how fast he is */
};
enum { IS_HIDDEN, COMES_OUT, RUSHES, HAS_MISSED, GOES_BACK, RESTS, IS_DOWN };
static uint32_t other_one(kr_ctx *c, const struct sith *s) {
    return swd_numbered_anywhere(c, s->is.number & 1 ? s->is.number + 1 : s->is.number - 1);
}
/* Whether he is there; else what it costs: still on his way up, or down */
static int is_there(kr_ctx *c, float to, float at, float speed, unsigned up, unsigned down) {
    if (speed > 0.0f && !(to > at)) return 1;
    if (!(0.0f > speed)) SPEND(up);
    else if (at > to) SPEND(down);
    else return 1;
    return 0;
}
static void rush(kr_ctx *c, uint32_t sith, struct sith *s) {
    float *speed = &s->is.place.z, *z = &s->is.at.m[14];
    *z += *speed;
    if (s->is.what == RUSHES) {
        if (!is_there(c, s->is.place.x, *z, *speed, 26, 30)) return;
        swd_is_not_told(c, sith);
        s->is.what = HAS_MISSED;
        swd_set_timer(c, sith, 60);
        *speed = -*speed;
    } else if (s->is.what == GOES_BACK) {
        if (!is_there(c, s->is.place.y, *z, *speed, 15, 19)) return;
        swd_is_not_told(c, sith);
        s->is.what = RESTS;
        swd_set_timer(c, sith, 180);
        *speed = -*speed;
        uint32_t part = swd_part(c, sith, 1);
        if (!part) {
            SPEND(38);
            return;
        }
        EDIT(struct object, part)->flags |= UNSEEN;
        swd_moves_no_more(c, sith);
    }
}
static void swing(kr_ctx *c, uint32_t sith) { swd_play(c, SOUNDS_OF(sith), 0, 0, place_address(sith)); }
static void sith_goes_on(kr_ctx *c, uint32_t sith, struct sith *s) {
    if (s->is.what == COMES_OUT || s->is.what == HAS_MISSED) {
        unsigned cost = s->is.what == COMES_OUT ? 23 : 55;
        s->is.what = s->is.what == COMES_OUT ? RUSHES : GOES_BACK;
        swd_is_told_now(c, sith);
        if (s->is.phase) swing(c, sith);
        else SPEND(cost);
    } else if (s->is.what == RESTS) {
        s->is.what = IS_HIDDEN;
        s->is.flags |= BOUNDS_HANG_ON;
    }
}
static void show(kr_ctx *c, uint32_t sith) {
    uint32_t part = swd_part(c, sith, 1);
    if (!part) return;
    EDIT(struct object, part)->flags &= ~(uint32_t)UNSEEN;
    swd_moves_now(c, sith);
}
static void sees(kr_ctx *c, uint32_t sith, struct sith *s, const struct object *who) {
    float speed = s->is.place.z, z = s->is.at.m[14];
    if (s->is.what != IS_HIDDEN) {
        SPEND(45);
    } else if (who->kind != A_VEHICLE) {
        SPEND(50);
    } else if (!(who->flags & CAN_BE_SEEN)) {
        SPEND(55);
    } else if (!(speed > 0.0f && who->at.m[14] - s->is.radius > z) && !(0.0f > speed)) {
        SPEND(75);
    } else if (!(speed > 0.0f) && !(z > who->at.m[14] + s->is.radius)) {
        SPEND(84);
    } else {
        uint32_t other = other_one(c, s);
        if (other) {
            struct object *o = EDIT(struct object, other);
            if (o->what != IS_HIDDEN) {
                SPEND(106);
                return;
            }
            show(c, other);
            o->flags &= ~(uint32_t)BOUNDS_HANG_ON;
            o->what = COMES_OUT;
            o->phase = 0;
            swd_set_timer(c, other, 19);
        }
        show(c, sith);
        s->is.what = COMES_OUT;
        s->is.phase = 1;
        swd_set_timer(c, sith, 19);
        swd_play(c, SOUNDS_OF(sith), 1, 0, place_address(sith));
    }
}
static void hurt_sith(kr_ctx *c, uint32_t part, int32_t by) {   /* On his way he always keeps one of his strength. */
    const struct object *o = VIEW(struct object, part);
    int32_t most = (uint16_t)o->strength - 1;
    swd_hurt(c, part, (uint32_t)(o->what != IS_HIDDEN && by > most ? most : by));
}
static void cuts(kr_ctx *c, uint32_t sith, struct sith *s, uint32_t vehicle) {
    uint32_t other = other_one(c, s);
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    v->speed.y += -0.15625f;
    if (v->is.number < 0) swd_rumble_once(c, ~v->is.number, 20);
    swd_flash(c, place_address(vehicle), 0x20404040u);
    swd_hit_somewhere(c, vehicle, -100, 0);
    if (other && VIEW(struct object, other)->what == RUSHES) {
        struct object *o = EDIT(struct object, other);
        o->what = GOES_BACK;
        o->place.z = -o->place.z;
        if (s->is.phase) swing(c, sith);
    }
    s->is.what = GOES_BACK;
    s->is.place.z = -s->is.place.z;
}
static void send_ghost(kr_ctx *c, uint32_t sith, const struct sith *s) {
    uint32_t object = swd_make(c, s->is.kit, 13, sizeof(struct ghost), WITH_MOVEMENT);
    struct ghost *g = EDIT(struct ghost, object);
    g->is.place = s->is.place;
    g->is.angles.x = 1820.0f;
    g->is.method = 0x8C0A44E0u;
    g->is.flags = IS_TOLD | NOT_WITH_TREE | MOVES;
    g->is.kind = A_SHOT;
    g->is.strength = 150;
    swd_enter(c, object);
    g->is.place.y -= 1.25f;
    g->target = object;
    swd_play(c, SOUNDS_OF(object), 5, 0, place_address(object));
    swd_set_timer(c, object, 120);
    (void)sith;
}
static void begin_sith(kr_ctx *c, uint32_t sith, struct sith *s) {
    swd_begin_movement(c, sith, 0);
    uint32_t part = swd_part(c, sith, 1);
    if (part) EDIT(struct object, part)->flags |= UNSEEN;
    float z = s->is.at.m[14];
    int up = s->is.at.m[10] > 0.0f;
    s->is.flags |= BOUNDS_HANG_ON;
    s->is.place = (vector){up ? z + 4.0f : z - 4.0f, z, up ? 0.10416667f : -0.10416667f};
}
PORT(8c0a4800) {
    ENTER(0x8c0a4800u);
    FRAME(28);
    uint32_t sith = c->r[4], argument = c->r[6];
    struct sith *s = EDIT(struct sith, sith);
    switch (c->r[5]) {
    case TICK:
        rush(c, sith, s);
        break;
    case BEGIN:
        begin_sith(c, sith, s);
        break;
    case TIME_IS_UP:
        sith_goes_on(c, sith, s);
        break;
    case TOUCHES: {
        const struct contact *t = VIEW(struct contact, argument);
        const struct object *other = VIEW(struct object, t->other);
        if (swd_is_zone(t->bounds)) {
            sees(c, sith, s, other);
            break;
        }
        int is_hit = s->is.what == RUSHES && other->kind == A_VEHICLE;
        if (is_hit) cuts(c, sith, s, t->other);
        if (is_hit || other->kind == A_SHOT) hurt_sith(c, t->part, (uint16_t)other->strength);
        break;
    }
    case HURT:
        hurt_sith(c, sith, (int32_t)argument);
        break;
    case WRECKED:
        s->is.what = IS_DOWN;
        if (argument) send_ghost(c, sith, s);
        else SPEND(12);
        break;
    }
    c->r[0] = 0;
}

/* ---- the towers ------------------------------------------------------------------------------------------------------------------------------- */

#define SPARKS_FLY 0x8C0DED14u                      /* vector */
/* Everybody is hit by it once. */
static int is_hit_by_fire(kr_ctx *c, uint32_t fire, uint32_t list, uint32_t vehicle) {
    if (swd_node_of(c, list, vehicle)) return 0;
    swd_add(c, list, vehicle);
    swd_flash(c, place_address(fire), 0x20808080u);
    swd_hit_somewhere(c, vehicle, -300, 0);
    EDIT(struct vehicle, vehicle)->speed.y += -0.15625f;
    return 1;
}
static struct list no_list(uint32_t list) { return (struct list){list + 4u, 0, list}; }

/* 0x8C0A4DE0: a wave that goes round once along route 32 */
struct wave {
    struct object is;
    int32_t left, so_far;
    uint32_t ends, curve;                           /* where it began, and where it is now */
    struct stepper x, z;
    uint32_t unknown[8];
    struct list has_hit;
};
_Static_assert(sizeof(struct wave) == 260 && offsetof(struct wave, has_hit) == 0xF8, "a wave");
#define WAVES_ROUTE 32
static int32_t wave(kr_ctx *c, uint32_t wave, uint32_t message, uint32_t argument) {
    ENTER(0x8c0a4de0u);
    FRAME(100);
    if (message == HOW_LARGE) return sizeof(struct wave);
    struct wave *w = EDIT(struct wave, wave);
    uint32_t list = wave + (uint32_t)offsetof(struct wave, has_hit);
    if (message == TICK) {
        static const vector up = {0.0f, -1.0f, 0.0f};
        if (--w->left > 0) {
            swd_step(c, 2, &w->x);
        } else {
            if (!w->so_far) {
                w->curve = swd_next_curve(c, w->curve);
                if (w->curve == w->ends) {
                    swd_delete_anywhere(c, wave);
                    return -1;
                }
            }
            swd_next_stretch(c, w->curve, &w->x, &w->so_far, &w->left);
        }
        vector ahead = {w->x.by, 0.0f, w->z.by}, *at = swd_at(wave);
        at->x = w->x.at;
        at->z = w->z.at;
        swd_direction(c, &ahead, &ahead);
        swd_stand_facing(c, &w->is.at, &ahead, &up);
    } else if (message == BEGIN) {
        swd_begin_movement_at(c, wave, 0, (uint32_t)(int32_t)*VIEW(int16_t, CLOCK));
        w->curve = swd_curve_of(c, WAVES_ROUTE);
        w->ends = w->curve = swd_nearest_curve(c, w->curve, &w->is.place, 22);
        w->so_far = 0;
        swd_next_stretch(c, w->curve, &w->x, &w->so_far, &w->left);
        const vector *from = &VIEW(struct curve_end, VIEW(struct curve, w->curve)->from)->place;
        *swd_at(wave) = w->is.place = (vector){from->x, *VIEW(float, LIQUID), from->z};
        w->is.flags |= IS_TOLD;
    } else if (message == TOUCHES) {
        const struct contact *t = VIEW(struct contact, argument);
        const struct object *other = VIEW(struct object, t->other);
        const struct bounds *b = VIEW(struct bounds, t->bounds);
        if (b->kind != BOX) {
            SPEND(16);
        } else if (b->how != 1) {
            SPEND(21);
        } else if (other->kind != A_VEHICLE) {
            SPEND(27);
        } else if (other->flags & FROZEN) {
            SPEND(31);
        } else if (!is_hit_by_fire(c, wave, list, t->other)) {
            SPEND(38);
        } else {
            vector *at = swd_at(t->other);
            at->y -= 0.625f;                        /* The sparks shall come from its upper side. */
            swd_sparks(c, t->other + 32u, SPARKS_FLY, 75, 16, 1);
            at->y += 0.625f;
        }
    } else if (message == END) {
        swd_empty(c, list);
    }
    return 0;
}
PORT(8c0a4de0) { c->r[0] = (uint32_t)wave(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C0A5120: the blast itself. When it is over, the tower goes on. */
struct blast {
    struct object is;
    uint32_t tower;
    struct list has_hit;
};
_Static_assert(sizeof(struct blast) == 184, "a blast");
static int32_t blast(kr_ctx *c, uint32_t blast, uint32_t message, uint32_t argument) {
    ENTER(0x8c0a5120u);
    FRAME(24);
    uint32_t list = blast + (uint32_t)offsetof(struct blast, has_hit);
    if (message == TIME_IS_UP) {
        swd_delete_anywhere(c, blast);
        swd_set_timer(c, VIEW(struct blast, blast)->tower, 30);         /* The memory is free now, but nobody has it yet. */
        return -2;
    }
    if (message == END) {
        swd_empty(c, list);
    } else if (message == TOUCHES) {
        const struct contact *t = VIEW(struct contact, argument);
        const struct object *other = VIEW(struct object, t->other);
        if (swd_is_zone(t->bounds) && other->kind == A_VEHICLE && !(other->flags & FROZEN) &&
                is_hit_by_fire(c, blast, list, t->other))
            swd_sparks(c, t->other + 32u, SPARKS_FLY, 75, 16, 1);
    }
    return 0;
}
PORT(8c0a5120) { c->r[0] = (uint32_t)blast(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C0A5280: the tower. It leaves a weapon behind. */
enum { STANDS, BURSTS, IS_GONE };
static void burst_tower(kr_ctx *c, uint32_t tower, struct object *o) {
    uint32_t mark = swd_mark_on(c, tower, 0x8000u);
    uint32_t object = swd_make(c, o->kit, 11, sizeof(struct blast), WITH_MOVEMENT);
    if (object) {
        struct blast *b = EDIT(struct blast, object);
        b->is.number = o->number;
        b->is.kind = A_WEAPON;
        b->is.flags |= MOVES;
        b->is.method = 0x8C0A5120u;
        b->tower = tower;
        b->has_hit = no_list(object + (uint32_t)offsetof(struct blast, has_hit));
        swd_piece_in_world(c, &b->is.at, tower, mark);
        swd_enter_lists(c, object);
        swd_set_timer(c, object, 79);
    }
    swd_play(c, SOUNDS_OF(tower), 3, 0, place_address(tower));
    swd_flash(c, place_address(tower), 0x20FF4040u);
    uint32_t second = swd_make(c, o->kit, 12, sizeof(struct wave), WITH_MOVEMENT);
    struct wave *w = EDIT(struct wave, second);
    w->is.flags |= IS_TOLD | MOVES;
    w->is.method = 0x8C0A4DE0u;
    w->is.place = o->place;
    w->has_hit = no_list(second + (uint32_t)offsetof(struct wave, has_hit));
    swd_enter(c, second);
    o->what = BURSTS;
}
static void hurt_tower(kr_ctx *c, uint32_t tower, struct object *o, uint32_t by) {
    if (o->what != STANDS) SPEND(17);
    else if (o->flags & UNHURT) SPEND(23);
    else if ((uint16_t)o->strength >= by) o->strength = (int16_t)(o->strength - (int32_t)by);
    else burst_tower(c, tower, o);
}
PORT(8c0a5280) {
    ENTER(0x8c0a5280u);
    FRAME(32);
    uint32_t tower = c->r[4], message = c->r[5], argument = c->r[6];
    struct object *o = EDIT(struct object, tower);
    if (message == TIME_IS_UP && o->what == BURSTS) {
        uint32_t weapon = swd_put_weapon(c, (uint32_t)(o->number - 43), swd_at(tower));
        if (weapon) {
            struct found *f = EDIT(struct found, weapon);
            f->jumps = 2;
            f->flies = (vector){o->at.m[8] * 0.20833334f, -0.017089844f, o->at.m[10] * 0.20833334f};
        }
        if (swd_leave_wreck(c, tower)) swd_ask(c, *VIEW(uint32_t, ANNOUNCE), tower, DESTROYED, 0);
        swd_set_timer(c, tower, 180);
        o->what = IS_GONE;
    } else if (message == TIME_IS_UP && o->what == IS_GONE) {
        swd_set_pitch(c, swd_play(c, SOUNDS_OF(tower), 3, 0, place_address(tower)), 0.65f);
    } else if (message == TOUCHES) {
        const struct object *other = VIEW(struct object, VIEW(struct contact, argument)->other);
        if (other->kind == A_SHOT) hurt_tower(c, tower, o, (uint16_t)other->strength);
        else SPEND(9);
    } else if (message == HURT) {
        hurt_tower(c, tower, o, argument);
    }
    c->r[0] = 0;
}

/* ---- the golden orb ----------------------------------------------------------------------------------------------------------------------------- */

/* 0x8C0A5540: the boulder. It falls where the orb was, and rolls out of the arena along the x axis. */
struct boulder {
    struct object is;                               /* `what`: 1 once it has landed */
    uint32_t orbs_place, unknown;
    vector speed;
};
_Static_assert(sizeof(struct boulder) == 188 && offsetof(struct boulder, speed) == 0xB0, "a boulder");
static int32_t break_boulder(kr_ctx *c, uint32_t boulder, struct boulder *b) {
    swd_is_not_told(c, boulder);
    b->is.place = *swd_at(boulder);
    swd_no_turn(c, &b->is.at);
    *swd_at(boulder) = b->is.place;
    swd_leave_wreck(c, boulder);
    return -1;
}
static int32_t roll(kr_ctx *c, uint32_t boulder, struct boulder *b) {
    if (b->is.what > 1) return 0;
    vector *at = swd_at(boulder);
    at->x += b->speed.x;
    at->y += b->speed.y;
    at->z += b->speed.z;
    b->is.angles.z += 546.0f;
    swd_turn_in_place(c, boulder);
    b->speed.y += 0.0024414062f;
    float ground = swd_height_under(c, boulder, at, NULL, NULL) - b->is.radius;
    if (!(ground > at->y)) {
        at->y = ground;
        if (b->is.phase) {
            b->is.phase--;
            b->speed.y *= 0.125f;
        } else {
            if (b->is.what == 0) {
                swd_quake(c, -341.33334f, 17.066668f);
                swd_play(c, *VIEW(uint32_t, SOUNDS), 6, 0, place_address(boulder));
                b->is.sound = (uint8_t)swd_play(c, SOUNDS_OF(boulder), 4, FOLLOWS, place_address(boulder));
                b->is.what = 1;
            }
            b->speed.y = 0.0f;
        }
    }
    if (!(at->x > 1151.0f) && !(at->y + b->is.radius > *VIEW(float, LIQUID))) return 0;
    return break_boulder(c, boulder, b);
}
static int32_t boulder_hits(kr_ctx *c, uint32_t boulder, struct boulder *b, const struct contact *t) {
    struct object *other = EDIT(struct object, t->other);
    if (other->kind == A_WEAPON || other->kind == A_SHOT) return 0;
    if (other->kind == A_VEHICLE) {
        swd_flash(c, place_address(t->other), 0x20404040u);
        if (other->at.m[12] > b->is.at.m[12]) {    /* It is before the boulder. */
            vector place = *swd_at(t->other), push = {0.2328333f, -0.06984999f, 0.0f};
            uint32_t touch = IN_FRAME(24);
            if (swd_find_touch_of_other(c, boulder, t, touch)) {
                const vector *corner = &VIEW(struct touch, touch)->place;
                place = (vector){corner->x * 0.25f, corner->y * 0.25f, corner->z * 0.25f};
                swd_place(c, &other->at, &place, &place);
            }
            push.z = other->at.m[14] > b->is.at.m[14] ? 0.18626663f : -0.18626663f;
            swd_push_in_world(c, t->other, &push, &place);
        }
        swd_hit_somewhere(c, t->other, -150, 0);
        return 0;
    }
    if (other->kind > A_WEAPON) SPEND(17);
    if (other->number < 83 || other->number > 90) return -1;
    swd_hurt(c, t->other, 300);
    return break_boulder(c, boulder, b);
}
static int32_t boulder(kr_ctx *c, uint32_t boulder, uint32_t message, uint32_t argument) {
    ENTER(0x8c0a5540u);
    FRAME(128);
    struct boulder *b = EDIT(struct boulder, boulder);
    switch (message) {
    case TICK:
        return roll(c, boulder, b);
    case TIME_IS_UP:
        b->is.flags &= ~(uint32_t)GONE;
        break;
    case TOUCHES:
        return boulder_hits(c, boulder, b, VIEW(struct contact, argument));
    case END:
        swd_stop_sound(c, b->is.sound);
        swd_set_timer(c, b->orbs_place, 3600);
        break;
    case WRECKED:
        if (!argument) break;
        swd_delete_anywhere(c, boulder);
        return -1;
    }
    return 0;
}
PORT(8c0a5540) { c->r[0] = (uint32_t)boulder(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C0A59A0: the orb. others[0] is who has it. */
struct orb {
    struct object is;                               /* `what`: below */
    uint32_t its_place, middle;                     /* objects: where it comes from, and what of it turns */
    float bobs;                                     /* an angle */
    float falls;                                    /* cells a tick */
    uint32_t unknown;
};
_Static_assert(sizeof(struct orb) == 188, "the orb");
enum { FALLS, SLOWS_DOWN, FLOATS };
static void turn_middle(kr_ctx *c, const struct orb *o) {
    vector *angles = &EDIT(struct object, o->middle)->angles;
    angles->x = swd_turned(angles->x + 136.0f);
    angles->y = swd_turned(angles->y + 136.0f);
    swd_turn_in_place(c, o->middle);
}
static void come_down(kr_ctx *c, uint32_t orb, struct orb *o) {
    float *y = &swd_at(orb)->y;
    if (o->is.what == FALLS) {
        *y += o->falls;
        if (o->is.place.y - 4.6875f > *y) SPEND(28);
        else o->is.what = SLOWS_DOWN;
    } else if (o->is.what == SLOWS_DOWN) {
        turn_middle(c, o);
        float falls = o->falls - 0.0024414062f;
        o->falls = falls > 0.0024414062f ? falls : 0.0024414062f;
        *y += o->falls;
        if (o->is.place.y > *y) {
            SPEND(64);
        } else {
            *y = o->is.place.y;
            o->is.what = FLOATS;
        }
    } else if (o->is.what == FLOATS) {
        turn_middle(c, o);
        *y = 0.15625f * kr_turn_sine((uint32_t)whole(o->bobs)) + o->is.place.y;
        o->bobs += 546.0f;
        if (o->bobs > 65536.0f) o->bobs -= 65536.0f;
        else SPEND(69);
    }
}
static void give_orb(kr_ctx *c, uint32_t orb, struct orb *o, uint32_t vehicle) {
    uint32_t object = swd_make(c, o->is.kit, 10, sizeof(struct boulder), WITH_MOVEMENT);
    struct boulder *b = EDIT(struct boulder, object);
    b->is.flags |= IS_TOLD | GONE | MOVES;
    b->is.method = 0x8C0A5540u;
    b->is.place = o->is.place;
    b->orbs_place = orb;
    swd_enter(c, object);
    b->orbs_place = o->its_place;
    b->speed.x = 0.20954996f;
    b->speed.y = -0.07324219f;
    swd_set_timer(c, object, 60);
    swd_flash(c, place_address(orb), 0x2020FFFFu);
    swd_play(c, SOUNDS_OF(orb), 1, 0, place_address(orb));
    swd_set_timer(c, orb, 1800);
    swd_is_not_told(c, orb);
    o->is.flags |= UNSEEN | GONE;
    swd_end_power(c, vehicle);
    o->is.others[0] = vehicle;
    swd_is_untouchable(c, vehicle);
}
static int32_t orb(kr_ctx *c, uint32_t orb, uint32_t message, uint32_t argument) {
    ENTER(0x8c0a59a0u);
    FRAME(28);
    struct orb *o = EDIT(struct orb, orb);
    if (message == TICK) {
        come_down(c, orb, o);
    } else if (message == TOUCHES) {
        uint32_t vehicle = VIEW(struct contact, argument)->other;
        const struct object *v = VIEW(struct object, vehicle);
        if (v->kind != A_VEHICLE) {
            SPEND(27);
        } else if (v->flags & FROZEN) {
            SPEND(32);
        } else if (!v->strength) {
            SPEND(36);
        } else {
            give_orb(c, orb, o, vehicle);
            return -1;
        }
    } else if (message == TIME_IS_UP) {
        swd_is_touchable_again(c, o->is.others[0]);
        swd_delete_anywhere(c, orb);
        return -1;
    }
    return 0;
}
PORT(8c0a59a0) { c->r[0] = (uint32_t)orb(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C0A5D20: where it comes from, out of the sky */
PORT(8c0a5d20) {
    ENTER(0x8c0a5d20u);
    FRAME(16);
    uint32_t from = c->r[4], message = c->r[5];
    struct object *f = EDIT(struct object, from);
    if (message == BEGIN) {
        swd_set_glow(c, 2, swd_picture_of(c, from));
        uint32_t part = swd_part(c, from, 1);
        if (part) EDIT(struct object, part)->flags |= UNSEEN;
        f->flags |= UNSEEN | GONE;
        swd_set_timer(c, from, 120);
    } else if (message == TIME_IS_UP) {
        uint32_t orb = swd_make(c, f->kit, 9, sizeof(struct orb), WITH_MOVEMENT);
        struct orb *o = EDIT(struct orb, orb);
        o->is.flags |= IS_TOLD | MOVES;
        o->is.method = 0x8C0A59A0u;
        o->is.place = f->place;
        o->its_place = from;
        o->middle = swd_part(c, orb, 1);
        swd_enter(c, orb);
        swd_at(orb)->y -= 93.75f;
        o->falls = 0.14648438f;
    }
    c->r[0] = 0;
}
