/* OpenDemolition's port: the second Death Star: the great laser with its eight beams, TIE fighters that fly through the trench when
 * somebody is in it, gun towers, tunnels, and force fields that throw whoever drives into them.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "arenas.h"
#include "camera.h"
#include "curves.h"
#include "effects.h"
#include "match.h"
#include "shots.h"
#include "sound.h"
#include "terrain.h"
#include "things.h"

#include <math.h>

/* What a TIE fighter drops when it is shot down: there can be one of each lying about. */
#define LIES_THERE 0x8C0E9378u                      /* int8_t[3] */

/* 0x8C099960: the arena itself */
PORT(8c099960) {
    ENTER(0x8c099960u);
    FRAME(8);
    uint32_t object = c->r[4], message = c->r[5];
    if (message == TAKEN) {
        swd_weapon_is_taken(object, c->r[6], LIES_THERE);
    } else {
        if (message == BEGIN) {
            *EDIT(uint32_t, CLIPPED) = 1;
            for (uint32_t i = 0; i < DROPPED_KINDS; i++) *EDIT(uint8_t, LIES_THERE + i) = 0;
        }
        swd_usual_arena(c, object, message);
    }
    c->r[0] = 0;
}

/* ---- TIE fighters ----------------------------------------------------------------------------------------------------------------------- */

struct fighter {
    struct object is;                               /* `what`: below */
    uint32_t gun;                                   /* an object */
    int16_t unknown_ac, lane;                       /* 1 if it flies in the one with the greater z */
    int16_t changes, shots;                         /* how often it has changed that; how many shots until it does */
    uint32_t unknown_b4;
    vector goal;
    uint32_t unknown_c4;
    vector ahead;
    uint32_t unknown_d4;
    vector drift;
    float speed;
    uint32_t unknown_e8[3];
    int32_t ticks;                                  /* until the next part of its way */
    struct stepper way[4], rest[4];                 /* x, y, z and how it leans */
};
_Static_assert(sizeof(struct fighter) == 376 && offsetof(struct fighter, way) == 0xF8, "a TIE fighter");
enum { DIVES, LEVELS_OUT, ATTACKS, CHANGES_LANE, CLIMBS, FLIES_OFF };
#define TIE_SPEED 0.5587999f

/* 0x8C099A60: drops a weapon, but not if it was shot down on its way there or back */
static void drop_weapon(kr_ctx *c, uint32_t fighter) {
    ENTER(0x8c099a60u);
    FRAME(28);
    const struct object *f = VIEW(struct object, fighter);
    if (f->what != ATTACKS && f->what != CHANGES_LANE) return;
    if (swd_all_lie_there(LIES_THERE)) return;
    uint32_t which = swd_next_to_drop(c, (uint32_t)(swd_random(c) * DROPPED_KINDS / 32768), LIES_THERE, 9);
    uint32_t thing = swd_put_weapon(c, which + FIRST_DROPPED, PLACE_IN(&f->at));
    if (thing) EDIT(struct found, thing)->jumps = 2;
    *EDIT(uint8_t, LIES_THERE + which) = 1;
}
PORT(8c099a60) { drop_weapon(c, c->r[4]); }

/* 0x8C099B20: axes that face where something flies, but level, and lean to the side */
static void lean(kr_ctx *c, matrix *result, vector *ahead, float angle) {
    ENTER(0x8c099b20u);
    FRAME(156);
    matrix facing, leaning;
    swd_no_turn(c, &facing);
    swd_no_turn(c, &leaning);
    uint32_t turn = (uint32_t)whole(angle);
    float sine = kr_turn_sine(turn), cosine = kr_turn_sine(turn + 0x4000u);
    leaning.m[0] = leaning.m[5] = cosine;
    leaning.m[1] = sine;
    leaning.m[4] = -sine;
    ahead->y = 0.0f;
    swd_unit_of(c, ahead, ahead);
    swd_face(c, &facing, ahead);
    swd_turn_both(c, &facing, &leaning, result);
}
PORT(8c099b20) { lean(c, EDIT(matrix, c->r[4]), EDIT(vector, c->r[5]), kr_f(c, 4)); }

/* 0x8C099BC0: how it comes into the trench, in two curves */
static void plan_dive(kr_ctx *c, struct fighter *f) {
    ENTER(0x8c099bc0u);
    FRAME(184);
    const vector at = *PLACE_IN(&f->is.at), *goal = &f->goal;
    vector away = {goal->x - at.x, goal->y - at.y, goal->z - at.z}, ahead;
    swd_direction(c, &away, &ahead);
    float side = ahead.z > 0.0f ? 1.0f : -1.0f, middle = away.z * 0.75f + at.z;
    struct both way[4] = {{at.x, at.x}, {at.y, at.y}, {at.z, middle}, {0.0f, -8192.0f}};
    struct both speed[4] = {{0.0f, 0.0f}, {0.0f, 0.0f}, {0.0f, side * 16.763998f}, {0.0f, -0.0f}};
    swd_begin_steps(c, way, speed, 4, f->way, 0.016666668f);
    struct both rest[4] = {{at.x, goal->x}, {at.y, goal->y}, {middle, goal->z}, {-8192.0f, -65536.0f}};
    struct both then[4] = {{0.0f, goal->x - at.x > 0.0f ? 67.05599f : -67.05599f}, {0.0f, 0.0f}, {side * 33.527996f, 0.0f},
                           {-136.53334f, 0.0f}};
    swd_begin_steps(c, rest, then, 4, f->rest, 0.008333334f);
    f->ticks = 60;
}
PORT(8c099bc0) { plan_dive(c, EDIT(struct fighter, c->r[4])); }

/* 0x8C099E20: and out of it again */
static void plan_climb(kr_ctx *c, struct fighter *f) {
    ENTER(0x8c099e20u);
    FRAME(200);
    const float fast = 67.05599f;
    const vector at = *PLACE_IN(&f->is.at), *goal = &f->goal;
    vector away = {goal->x - at.x, goal->y - at.y, goal->z - at.z}, ahead;
    swd_direction(c, &away, &ahead);
    vector middle = {away.x * 0.75f + at.x, away.y * 0.5f + at.y, away.z * 0.25f + at.z};
    float up = away.y * 0.75f;
    struct both way[4] = {{at.x, middle.x}, {at.y, middle.y}, {at.z, middle.z}, {0.0f, 73728.0f}};
    struct both speed[4] = {{f->is.at.m[8] > 0.0f ? fast : -fast, ahead.x * fast}, {0.0f, up}, {0.0f, ahead.z * fast}, {0.0f, 0.0f}};
    swd_begin_steps(c, way, speed, 4, f->way, 0.008333334f);
    struct both then[4] = {{ahead.x * fast, 0.0f}, {up, 0.0f}, {ahead.z * fast, 0.0f}, {-136.53334f, 0.0f}};
    away = (vector){goal->x - middle.x, goal->y - middle.y, goal->z - middle.z};
    swd_direction(c, &away, &ahead);
    struct both rest[4] = {{middle.x, goal->x}, {middle.y, goal->y}, {middle.z, goal->z}, {73728.0f, 73728.0f}};
    then[0].to = ahead.x * fast;
    then[2].to = ahead.z * fast;
    swd_begin_steps(c, rest, then, 4, f->rest, 0.008333334f);
    f->ticks = 120;
}
PORT(8c099e20) { plan_climb(c, EDIT(struct fighter, c->r[4])); }

/* 0x8C09A100: over to the other lane, with a roll */
static void plan_change(kr_ctx *c, struct fighter *f) {
    ENTER(0x8c09a100u);
    FRAME(72);
    float z = f->is.at.m[14];
    int left = f->is.at.m[8] > 0.0f ? (f->lane ^ 1) != 0 : f->lane != 0;
    struct both way[2] = {{z, (f->lane ? -3.0f : 3.0f) + z}, {0.0f, left ? -4096.0f : 4096.0f}};
    static const struct both still[2];
    swd_begin_steps(c, way, still, 2, f->way, 0.016666668f);
    f->ticks = 60;
}
PORT(8c09a100) { plan_change(c, EDIT(struct fighter, c->r[4])); }

/* 0x8C09A1E0: its guns, which fire in turns. others[0] is where the second one is, and counts the shots in `what`. */
static int32_t fighter_gun(kr_ctx *c, uint32_t gun, uint32_t message, uint32_t argument) {
    ENTER(0x8c09a1e0u);
    FRAME(32);
    struct object *g = EDIT(struct object, gun);
    if (message == BEGIN) {
        uint32_t piece = IN_FRAME(0), on = swd_find_mark(c, argument, 0x8001u, piece);
        if (on) {
            uint32_t second = swd_make_empty(c, sizeof(struct object));
            swd_hang_on_piece(c, on, *VIEW(uint32_t, piece), second);
            g->others[0] = second;
        }
        return 0;
    }
    if (message != FIRE) return 0;
    uint32_t light = swd_make(c, THE_KIT, 69, sizeof(struct object), WITH_MOVEMENT);
    uint32_t shot = swd_make(c, THE_KIT, 58, sizeof(struct shot), WITH_MOVEMENT), from = gun;
    if (g->others[0] && ++EDIT(struct object, g->others[0])->what & 1) from = g->others[0];
    struct shot *s = EDIT(struct shot, shot);
    struct object *l = EDIT(struct object, light);
    s->owner = gun;
    s->is.number = g->number;
    s->is.kind = A_SHOT;
    swd_copy_blocks(c, &s->is.at, VIEW(matrix, swd_in_world(c, from)), 4);
    s->is.place = *PLACE_IN(&s->is.at);
    swd_no_turn(c, &l->at);
    swd_hang_last(c, from, light);
    s->is.what = 3;
    s->is.flags = IS_TOLD | MOVES;
    s->is.strength = 40;
    s->is.method = GUN_SHOT;
    s->left = 120;
    float ahead = 0.5f * s->is.at.m[8];
    s->flies = (vector){(s->is.at.m[8] > 0.0f ? TIE_SPEED : -TIE_SPEED) + ahead, 0.0f, 0.0f};
    swd_enter_lists(c, shot);
    l->flags = FACES_US;
    l->method = A_LIGHT;
    swd_moves_now(c, light);
    swd_set_pitch(c, swd_play(c, *VIEW(uint32_t, SOUNDS), 40, 11, place_address(shot)), 0.5f);
    return 0;
}
PORT(8c09a1e0) { c->r[0] = (uint32_t)fighter_gun(c, c->r[4], c->r[5], c->r[6]); }

static void follow(kr_ctx *c, uint32_t fighter, struct fighter *f, struct stepper *way) {
    swd_step(c, 4, way);
    *swd_at(fighter) = (vector){way[0].at, way[1].at, way[2].at};
    f->is.angles.z = (float)whole(way[3].at);
    vector flies = {way[0].by, way[1].by, way[2].by};
    swd_direction(c, &flies, &flies);
    lean(c, &f->is.at, &flies, f->is.angles.z);
}
static float along_trench(const struct fighter *f) { return f->is.at.m[8] > 0.0f ? TIE_SPEED : -TIE_SPEED; }
static int32_t fly(kr_ctx *c, uint32_t fighter, struct fighter *f) {
    vector *at = swd_at(fighter);
    at->x += f->drift.x;
    at->y += f->drift.y;
    at->z += f->drift.z;
    switch (f->is.what) {
    case DIVES:
    case CLIMBS:
        if (--f->ticks > 0) {
            follow(c, fighter, f, f->way);
            return 0;
        }
        f->ticks = 120;
        f->is.what++;
        if (f->is.what == FLIES_OFF) goto flies_off;
        /* fall through */
    case LEVELS_OUT: {
        if (--f->ticks > 0) {
            follow(c, fighter, f, f->rest);
            return 0;
        }
        f->is.what = ATTACKS;
        const vector *end = PLACE_IN(&VIEW(struct object, swd_numbered(c, EXAMPLES, f->is.number > 35 ? f->is.number - 2 : f->is.number + 2, 0))->at);
        f->goal = (vector){end->x, at->y, end->z};
        swd_set_timer(c, fighter, (0.0f > f->is.at.m[8] ? f->lane == 1 : f->lane == 0) ? 3 : 12);
        f->changes = 0;
        f->shots = 5;
    }   /* fall through */
    case ATTACKS:
        at->x = along_trench(f) + at->x;
        if (!(0.9375f > fabsf(at->x - f->goal.x))) return 0;
        f->is.what = CLIMBS;
        f->goal = (vector){f->is.at.m[8] * 70.3125f + at->x, at->y - 31.25f, at->z - f->is.at.m[8] * 23.4375f};
        plan_climb(c, f);
        swd_no_timer(c, fighter);
        return 0;
    case CHANGES_LANE: {
        swd_step(c, 2, f->way);
        at->z = f->way[0].at;
        f->is.angles.z = (float)whole(f->way[1].at * 16.0f);
        at->x = along_trench(f) + at->x;
        vector ahead = {f->is.at.m[8], f->is.at.m[9], f->is.at.m[10]};
        lean(c, &f->is.at, &ahead, f->is.angles.z);
        if (--f->ticks <= 1) f->is.what = ATTACKS;
        return 0;
    }
    case FLIES_OFF:
    flies_off:
        if (--f->ticks > 0) {
            follow(c, fighter, f, f->rest);
            return 0;
        }
        swd_delete_anywhere(c, fighter);
        return -1;
    }
    return 0;
}
static void go_on_attacking(kr_ctx *c, uint32_t fighter, struct fighter *f) {
    if (f->is.what == DIVES) {                     /* The second one begins later. */
        swd_is_told_now(c, fighter);
    } else if (!f->gun) {
        SPEND(12);
    } else if (--f->shots > 0) {
        swd_send(c, f->gun, FIRE, fighter);
        swd_set_timer(c, fighter, 12);
    } else {
        f->shots = 3;
        swd_set_timer(c, fighter, 65);
        if (f->changes++ > 1) {
            f->is.what = ATTACKS;
        } else {
            plan_change(c, f);
            f->lane ^= 1;
            f->is.what = CHANGES_LANE;
        }
    }
}
static void begin_fighter(kr_ctx *c, uint32_t fighter, struct fighter *f) {
    f->is.flags &= ~(uint32_t)GONE;
    uint32_t piece = IN_FRAME(120), on = swd_find_mark(c, fighter, 0x8000u, piece);
    uint32_t gun = swd_make_with_method(c, 0x8C09A1E0u, THE_KIT, NONE, WITH_MOVEMENT);
    struct object *g = EDIT(struct object, gun);
    g->number = f->is.number;
    g->what = 0;
    g->flags |= GONE;
    swd_send(c, gun, BEGIN, fighter);
    swd_hang_on_piece(c, on, *VIEW(uint32_t, piece), gun);
    f->gun = gun;
    if (swd_has_movement(c, fighter)) f->is.flags |= MOVES;
    f->is.sound = (uint8_t)swd_play(c, SOUNDS_OF(fighter), 0, FOLLOWS | RISES_AND_FALLS, place_address(fighter));
    swd_set_volume(c, f->is.sound, 4.0f);
}
static void fighter_touches(kr_ctx *c, uint32_t fighter, struct fighter *f, const struct contact *t) {
    const struct object *other = VIEW(struct object, t->other);
    if (other->kind != A_VEHICLE) return;
    uint32_t touch = IN_FRAME(48);
    swd_find_touch_of_other(c, fighter, t, touch);
    vector push = {f->drift.x, 0.0f, 0.0f}, place = VIEW(struct touch, touch)->place;
    swd_place(c, &other->at, &place, &place);
    swd_push_in_world(c, t->other, &push, &place);
    swd_hit_at(c, t->other, other->number < 0 ? -25 : -10, PLACE_IN(&f->is.at), 1);
}
/* 0x8C09A3C0 */
static int32_t fighter(kr_ctx *c, uint32_t fighter, uint32_t message, uint32_t argument) {
    ENTER(0x8c09a3c0u);
    FRAME(160);
    struct fighter *f = message == HOW_LARGE ? NULL : EDIT(struct fighter, fighter);
    uint32_t has_burst = 0;
    switch (message) {
    case TICK:
        return fly(c, fighter, f);
    case BEGIN:
        begin_fighter(c, fighter, f);
        return 0;
    case TIME_IS_UP:
        go_on_attacking(c, fighter, f);
        return 0;
    case TOUCHES:
        fighter_touches(c, fighter, f, VIEW(struct contact, argument));
        has_burst = swd_hurt_by_shot(c, VIEW(struct contact, argument));
        break;
    case HURT:
        has_burst = swd_hurt(c, fighter, (argument + 1u) * 32u);
        break;
    case END:
        swd_stop_sound(c, f->is.sound);
        f->is.sound = 0;
        return 0;
    case WRECKED:
        if (argument) {
            SPEND(8);
            return 0;
        }
        f->is.others[0] = 0;
        f->gun = 0;
        swd_stop_sound(c, f->is.sound);
        f->is.sound = 0;
        drop_weapon(c, fighter);
        return 0;
    case HOW_LARGE:
        return sizeof(struct fighter);
    default:
        return 0;
    }
    if (has_burst) return -1;
    SPEND(99);
    return 0;
}
PORT(8c09a3c0) { c->r[0] = (uint32_t)fighter(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C09AAE0: one like an example */
static uint32_t fighter_like(kr_ctx *c, uint32_t example) {
    ENTER(0x8c09aae0u);
    FRAME(12);
    const struct object *e = VIEW(struct object, example);
    uint32_t fighter = swd_make_with_method(c, 0x8C09A3C0u, e->kit, e->piece, WITH_MOVEMENT);
    struct object *f = EDIT(struct object, fighter);
    f->kind = 4;
    f->full_strength = e->strength;
    f->strength = 10;
    f->flags = (e->flags & ~(uint32_t)(IS_TOLD | GONE | UNSEEN)) | NOT_WITH_TREE;
    f->number = e->number;
    f->place = e->place;
    f->angles = e->angles;
    f->phase = e->phase;
    if (swd_has_movement(c, fighter)) f->flags |= MOVES;
    return fighter;
}
PORT(8c09aae0) { c->r[0] = fighter_like(c, c->r[4]); }

/* 0x8C09ABA0: whether any vehicle is in the trench */
static int in_trench(kr_ctx *c) {
    ENTER(0x8c09aba0u);
    EACH_NODE(node, ALL, 19) {
        const struct object *o = VIEW(struct object, THING_AT(node));
        if (o->kind == A_VEHICLE && !(1086.0f > o->at.m[14]) && !(o->at.m[14] > 1098.0f)) return 1;
    }
    return 0;
}
PORT(8c09aba0) { c->r[0] = (uint32_t)in_trench(c); }

/* 0x8C09AC00: where they come from. 34 and 35 are at one end, 36 and 37 at the other. When somebody has been in the trench for four
 * seconds, two come, and the next 14 seconds later from the other end. The ticks are counted in `full_strength`. */
enum { ONE_END = 34, OTHER_END = 36 };
static void aim_fighter(kr_ctx *c, struct fighter *f, const struct object *from) {
    f->goal.x = from->at.m[12];
    float y = from->at.m[13];
    f->goal.y = swd_random(c) & 3 ? y : -4.6875f + y;
    f->goal.z = from->at.m[14];
}
static void place_fighter(struct fighter *f) {
    f->is.place = (vector){f->goal.x - f->ahead.x * 46.875f, f->goal.y - 6.25f, f->ahead.x * 43.75f + f->goal.z};
}
static void send_fighters(kr_ctx *c, uint32_t end) {
    const struct object *a = VIEW(struct object, end);
    uint32_t beside = swd_numbered(c, EXAMPLES, a->number + 1, 0);
    const struct object *b = VIEW(struct object, beside);
    uint32_t first = fighter_like(c, end), second = fighter_like(c, beside);
    struct fighter *f = EDIT(struct fighter, first), *s = EDIT(struct fighter, second);
    s->is.what = f->is.what = DIVES;
    aim_fighter(c, f, a);
    aim_fighter(c, s, b);
    f->ahead = (vector){-a->at.m[8], -a->at.m[9], -a->at.m[10]};
    s->ahead = (vector){-b->at.m[8], -b->at.m[9], -b->at.m[10]};
    f->is.angles.y -= 16384.0f;
    s->is.angles.y -= 16384.0f;
    s->lane = 1;
    if (a->number >= OTHER_END) {                  /* There the second one comes first. */
        uint32_t other = first;
        first = second;
        second = other;
        f = EDIT(struct fighter, first);
        s = EDIT(struct fighter, second);
    }
    place_fighter(f);
    place_fighter(s);
    f->is.flags |= IS_TOLD;
    swd_turn_in_place(c, first);
    swd_turn_in_place(c, second);
    swd_enter(c, first);
    swd_enter(c, second);
    swd_set_timer(c, second, 15);
    plan_dive(c, f);
    plan_dive(c, s);
    s->speed = f->speed = TIE_SPEED;
    uint32_t next = swd_numbered(c, EXAMPLES, a->number == ONE_END ? OTHER_END : ONE_END, 0);
    EDIT(struct object, next)->full_strength = 0;
    swd_set_timer(c, next, 840);
}
static uint32_t fighters(kr_ctx *c, uint32_t end, uint32_t message) {
    ENTER(0x8c09ac00u);
    FRAME(48);
    if (message == MAKE) {                         /* `end` is a kit then. */
        uint32_t made = swd_make_empty(c, sizeof(struct object));
        EDIT(struct object, made)->kit = end;
        return made;
    }
    struct object *e = EDIT(struct object, end);
    if (message == BEGIN) {
        e->flags |= UNSEEN | GONE;
        if (e->number == ONE_END) swd_set_timer(c, end, 5);
    } else if (message == TIME_IS_UP) {
        e->full_strength = in_trench(c) ? (int16_t)(e->full_strength + 1) : 0;
        if ((uint16_t)e->full_strength > 7) send_fighters(c, end);
        else swd_set_timer(c, end, 30);
    }
    return 0;
}
PORT(8c09ac00) { c->r[0] = fighters(c, c->r[4], c->r[5]); }

/* ---- the laser -------------------------------------------------------------------------------------------------------------------------- */

/* 0x8C09AF80: one of the eight beams that meet: first it glows, then it fires, and gets thin. */
struct beam {
    struct object is;                               /* `what`: below */
    uint32_t fire, glow;                            /* objects that hang on it, */
    matrix fire_at, glow_at;                        /* and how these are when they have their full size */
    float size;
};
_Static_assert(sizeof(struct beam) == 308 && offsetof(struct beam, size) == 0x130, "a beam");
enum { IS_OFF, GLOWS_SOON, GLOWS, FIRES_SOON, FIRES, FADES, IS_OVER };
static float larger(float size, float by) { return 1.0f > size + by ? size + by : 1.0f; }
static float smaller(float size) { return size - 0.06666667f > 0.015625f ? size - 0.06666667f : 0.015625f; }
static void set_glow(kr_ctx *c, const struct beam *b) {
    vector size = {b->size, b->size, b->size};
    swd_stretched(c, &b->glow_at, &size, &EDIT(struct object, b->glow)->at);
}
static uint32_t hang_piece(kr_ctx *c, uint32_t kit, uint32_t piece, uint32_t flags, int16_t number) {
    uint32_t object = swd_make(c, kit, piece, sizeof(struct object), WITH_MOVEMENT);
    if (!object) return 0;
    struct object *o = EDIT(struct object, object);
    o->flags = flags ? o->flags | flags : 0;
    o->number = number;
    o->kind = A_WEAPON;
    return object;
}
static void set_axis(struct object *o, const struct beam *b, uint32_t axis) {
    for (uint32_t i = 4u * axis; i < 4u * axis + 3u; i++) o->at.m[i] = b->fire_at.m[i] * b->size;
}
static void begin_glow(kr_ctx *c, uint32_t beam, struct beam *b) {
    uint32_t glow = hang_piece(c, b->is.kit, 160, GONE, b->is.number);
    if (glow) {
        struct object *g = EDIT(struct object, glow);
        swd_no_turn(c, &g->at);
        swd_hang_first(c, beam, glow);
        swd_begin_movement(c, glow, 0);
        swd_moves_now(c, glow);
        b->glow = glow;
        swd_is_told_now(c, beam);
        swd_copy_blocks(c, &b->glow_at, &g->at, 4);
        b->size = 0.05f;
        set_glow(c, b);
    }
    b->is.what = GLOWS;
    swd_take_radius(c, beam);
    swd_set_timer(c, beam, 120);
}
static void begin_fire(kr_ctx *c, uint32_t beam, struct beam *b) {
    uint32_t fire = swd_make(c, b->is.kit, 159, sizeof(struct object), WITH_MOVEMENT);
    if (fire) {
        struct object *f = EDIT(struct object, fire);
        swd_play_on(c, b->is.sound, SOUNDS_OF(beam), 1, 5, own_place_address(beam));
        f->flags = 0;
        f->number = b->is.number;
        f->kind = A_WEAPON;
        swd_no_turn(c, &f->at);
        swd_hang_first(c, beam, fire);
        swd_begin_movement(c, fire, 0);
        swd_moves_now(c, fire);
        b->fire = fire;
        swd_copy_blocks(c, &b->fire_at, &f->at, 4);
        b->size = 0.015625f;
        for (int i = 8; i < 11; i++) f->at.m[i] *= b->size;
    }
    b->is.what = FIRES;
    swd_take_radius(c, beam);
    swd_set_timer(c, beam, 360);
}
static int32_t beam(kr_ctx *c, uint32_t beam, uint32_t message, uint32_t argument) {
    ENTER(0x8c09af80u);
    FRAME(44);
    struct beam *b = message == HOW_LARGE ? NULL : EDIT(struct beam, beam);
    switch (message) {
    case TICK:
        if (b->is.what == GLOWS) {
            b->size = larger(b->size, 0.008333334f);
            set_glow(c, b);
            swd_set_pitch(c, b->is.sound, b->size + b->size);
        } else if (b->is.what == FIRES) {
            b->size = larger(b->size, 0.06666667f);
            set_axis(EDIT(struct object, b->fire), b, 2);
        } else if (b->is.what == FADES) {
            b->size = smaller(b->size);
            set_axis(EDIT(struct object, b->fire), b, 0);
            set_axis(EDIT(struct object, b->fire), b, 1);
        }
        break;
    case BEGIN:
        b->is.what = GLOWS_SOON;
        swd_set_timer(c, beam, 0);
        break;
    case TIME_IS_UP:
        switch (b->is.what++) {
        case GLOWS_SOON:
            begin_glow(c, beam, b);
            break;
        case GLOWS:
            begin_fire(c, beam, b);
            break;
        case FIRES_SOON:
            break;
        case FIRES:
            swd_set_timer(c, beam, 15);
            break;
        case FADES:
            swd_delete_anywhere(c, beam);
            return -1;
        default:
            SPEND(22);
        }
        break;
    case TOUCHES:
    case HURT:
        return swd_usual_target(c, beam, message, argument);
    case HOW_LARGE:
        return sizeof(struct beam);
    case END:
    case WRECKED:
        swd_stop_sound(c, b->is.sound);
        b->is.sound = 0;
        break;
    }
    return 0;
}
PORT(8c09af80) { c->r[0] = (uint32_t)beam(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C09B440: what the beam in the middle touches */
#define SPARKS_FLY 0x8C0DEB10u                      /* vector */
PORT(8c09b440) {
    ENTER(0x8c09b440u);
    FRAME(104);
    uint32_t box = c->r[4];
    const struct contact *t = c->r[5] == TOUCHES ? VIEW(struct contact, c->r[6]) : NULL;
    if (t && VIEW(struct object, t->other)->kind == A_VEHICLE) {
        const struct object *vehicle = VIEW(struct object, t->other);
        swd_hit_somewhere(c, t->other, -1, 1);
        if (!(swd_random(c) & 15)) {
            vector place;                           /* The game works it out, but the sparks come from the vehicle's middle. */
            uint32_t touch = IN_FRAME(0);
            swd_find_touch_of_other(c, box, t, touch);
            swd_place(c, &vehicle->at, &VIEW(struct touch, touch)->place, &place);
            ON_STACK(4) swd_sparks(c, t->other + 32u, SPARKS_FLY, 77, 12, 1);
            if (vehicle->number < 0) swd_flash(c, place_address(t->other), 0x08008000u);
            swd_play(c, *VIEW(uint32_t, SOUNDS), 51, 0, place_address(t->other));
        }
    }
    c->r[0] = 0;
}

/* 0x8C09B500: where the eight meet. That makes one great beam. */
struct laser {
    struct object is;                               /* `what`: IS_OFF to FADES */
    uint32_t beams[8];                              /* objects, all of these: the eight, */
    uint32_t fire, glow, box;                       /* the great one, its glow, and what vehicles touch */
    uint32_t kit;
    float size;
    uint32_t unknown[3];
};
_Static_assert(sizeof(struct laser) == 232 && offsetof(struct laser, kit) == 0xD4, "the laser");
enum { FIRST_ARM = 49, ARMS = 8 };
static int make_beams(kr_ctx *c, uint32_t laser, struct laser *l) {             /* Returns whether there is any arm left. */
    if (!swd_mark_on(c, laser, 0x8000u)) return 0;
    int any = 0;
    for (int32_t i = 0; i < ARMS; i++) {
        if (i) SPEND(93);
        uint32_t arm = swd_numbered_in_tree(c, FIRST_ARM + i), end = arm ? swd_mark_on(c, arm, 0x8000u) : 0;
        if (!end) continue;
        uint32_t beam = swd_make_empty(c, sizeof(struct beam));
        struct object *b = EDIT(struct object, beam);
        b->method = 0x8C09AF80u;
        swd_piece_in_world(c, &b->at, arm, end);
        b->flags |= GONE;
        b->kit = VIEW(struct object, arm)->kit;
        l->beams[i] = beam;
        swd_send(c, beam, BEGIN, 0);
        swd_enter_lists(c, beam);
        if (!any) {                                 /* One sound is enough for all of them. */
            any = 1;
            b->place = *swd_at(laser);
            b->sound = (uint8_t)swd_play(c, SOUNDS_OF(laser), 3, IS_MOVED, own_place_address(beam));
            swd_set_volume(c, b->sound, 2.0f);
        }
        l->kit = VIEW(struct object, arm)->kit;
    }
    return any;
}
static void begin_great_glow(kr_ctx *c, uint32_t laser, struct laser *l) {
    uint32_t glow = swd_make(c, l->kit, 160, sizeof(struct object), WITH_MOVEMENT);
    if (glow) {
        struct object *g = EDIT(struct object, glow);
        l->is.sound = (uint8_t)swd_play(c, SOUNDS_OF(laser), 3, IS_MOVED, place_address(laser));
        swd_set_volume(c, l->is.sound, 2.0f);
        g->flags |= GONE;
        g->number = l->is.number;
        g->kind = A_WEAPON;
        swd_no_turn(c, &g->at);
        g->at.m[0] = g->at.m[5] = g->at.m[10] = l->size = 0.05f;
        swd_hang_on_piece(c, laser, swd_mark_on(c, laser, 0x8000u), glow);
        swd_begin_movement(c, glow, 0);
        swd_moves_now(c, glow);
        l->glow = glow;
    }
    l->is.what = GLOWS;
    swd_set_timer(c, laser, 120);
}
static void make_box(kr_ctx *c, struct laser *l) {
    for (uint32_t part = l->is.child; part; part = VIEW(struct object, part)->sibling) {
        const struct object *p = VIEW(struct object, part);
        if (p->number == 1) {
            SPEND(175);
            uint32_t box = swd_make_empty(c, sizeof(struct object));
            struct object *b = EDIT(struct object, box);
            b->kind = A_WEAPON;
            b->flags |= NOT_WITH_TREE;
            b->number = l->is.number;
            b->method = 0x8C09B440u;
            b->bounds = p->bounds;
            swd_copy_blocks(c, &b->at, VIEW(matrix, swd_in_world(c, part)), 4);
            swd_enter_lists(c, box);
            b->radius = 20.0f;
            l->box = box;
            return;
        }
        if (p->sibling) SPEND(10);
    }
}
static void begin_great_fire(kr_ctx *c, uint32_t laser, struct laser *l) {
    uint32_t fire = swd_make(c, l->kit, 158, sizeof(struct object), WITH_MOVEMENT);
    if (fire) {
        struct object *f = EDIT(struct object, fire);
        f->flags = 0;
        f->number = l->is.number;
        f->kind = A_WEAPON;
        swd_play_on(c, l->is.sound, SOUNDS_OF(laser), 1, 5, place_address(laser));
        swd_no_turn(c, &f->at);
        swd_hang_on_piece(c, laser, swd_mark_on(c, laser, 0x8000u), fire);
        swd_begin_movement(c, fire, 0);
        swd_moves_now(c, fire);
        l->fire = fire;
        f->at.m[5] = l->size = 0.015625f;
        make_box(c, l);
    }
    l->is.what = FIRES;
    swd_set_timer(c, laser, 300);
}
static void take_away(kr_ctx *c, uint32_t *part) {
    if (!*part) return;
    swd_take_off(c, *part);
    swd_delete_with_shadow(c, *part);
    *part = 0;
}
static void end_fire(kr_ctx *c, uint32_t laser, struct laser *l) {
    swd_delete_anywhere(c, l->box);
    swd_play_on(c, l->is.sound, SOUNDS_OF(laser), 2, 0, place_address(laser));
    l->is.sound = 0;
    l->box = 0;
    take_away(c, &l->fire);
    take_away(c, &l->glow);
    l->is.what = IS_OFF;
    swd_take_radius(c, laser);
    swd_set_timer(c, laser, 600);
    swd_is_not_told(c, laser);
}
static void change_size(kr_ctx *c, uint32_t laser, struct laser *l) {
    if (l->is.what == GLOWS) {
        if (!l->glow) {
            SPEND(20);
            return;
        }
        float *m = EDIT(struct object, l->glow)->at.m;
        l->size = larger(l->size, 0.008333334f);
        m[0] = m[5] = m[10] = l->size;
        swd_take_radius(c, laser);
        swd_set_pitch(c, l->is.sound, l->size + l->size);
    } else if (l->is.what == FIRES) {
        if (!l->fire) {
            SPEND(17);
            return;
        }
        l->size = larger(l->size, 0.06666667f);
        EDIT(struct object, l->fire)->at.m[5] = l->size;
        swd_take_radius(c, laser);
    } else if (l->is.what == FADES) {
        if (!l->fire) {
            SPEND(49);
            return;
        }
        float *m = EDIT(struct object, l->fire)->at.m;
        l->size = smaller(l->size);
        m[0] = m[10] = l->size;
    }
}
static int32_t laser(kr_ctx *c, uint32_t laser, uint32_t message, uint32_t argument) {
    ENTER(0x8c09b500u);
    FRAME(52);
    struct laser *l = message == HOW_LARGE ? NULL : EDIT(struct laser, laser);
    switch (message) {
    case TICK:
        change_size(c, laser, l);
        break;
    case BEGIN:
        for (uint32_t part = l->is.child; part;) {
            struct object *p = EDIT(struct object, part);
            if (p->number) {
                p->kind = A_WEAPON;
                p->flags |= GONE;
            }
            part = p->sibling;
            if (part) SPEND(14);
        }
        l->is.far_model = l->is.model;
        swd_set_timer(c, laser, 900);
        break;
    case TIME_IS_UP:
        switch (l->is.what++) {
        case IS_OFF:
            if (make_beams(c, laser, l)) {
                swd_set_timer(c, laser, 60);
                swd_is_told_now(c, laser);
            } else {
                l->is.what = IS_OFF;
                swd_set_timer(c, laser, 3600);
            }
            break;
        case GLOWS_SOON:
            begin_great_glow(c, laser, l);
            break;
        case GLOWS:
            begin_great_fire(c, laser, l);
            break;
        case FIRES_SOON:
            break;
        case FIRES:
            swd_set_timer(c, laser, 15);
            break;
        case FADES:
            end_fire(c, laser, l);
            break;
        default:
            SPEND(18);
        }
        break;
    case TOUCHES:
    case HURT:
        return swd_usual_target(c, laser, message, argument);
    case HOW_LARGE:
        return sizeof(struct laser);
    case END:
    case WRECKED:
        l->is.what = IS_OFF;
        swd_no_timer(c, laser);
        swd_is_not_told(c, laser);
        l->glow = l->fire = 0;
        swd_stop_sound(c, l->is.sound);
        l->is.sound = 0;
        break;
    }
    return 0;
}
PORT(8c09b500) { c->r[0] = (uint32_t)laser(c, c->r[4], c->r[5], c->r[6]); }

/* ---- gun towers ------------------------------------------------------------------------------------------------------------------------- */

/* 0x8C09BC20: what turns on one. Its first child is the barrel, which goes up and down. How fast both do is kept where its place would
 * be, which of the two muzzles is next in `full_strength`. */
enum { NOBODY, AIMS, SHOOTS, LOWERS_IT };                       /* `what`; `phase`: ticks until the next shot */
static const struct gun_fires TOWER = {.light = 69, .shot = 60, .strength = 30, .flags_of_light = FACES_US, .down = 0.0f};
static void aim_tower(kr_ctx *c, uint32_t gun, struct object *g) {
    const vector *target = &VIEW(struct object, g->others[1])->place;
    const matrix *m = VIEW(matrix, swd_in_world(c, g->child));
    vector to = {target->x - m->m[12], target->y - m->m[13], target->z - m->m[14]}, ahead = {m->m[8], m->m[9], m->m[10]}, axis;
    struct object *barrel = EDIT(struct object, g->child);
    swd_direction(c, &to, &to);
    swd_cross(c, &axis, &ahead, &to);
    g->place.y = swd_steered(g->place.y, axis.y * 16384.0f, 16.0f, 128.0f);
    g->angles.y = swd_turned(g->angles.y + g->place.y);
    swd_turn_back(c, m, &axis, &axis);
    if (to.z * ahead.z + (to.x * ahead.x + to.y * ahead.y) > 0.707f) {
        g->place.x = swd_steered(g->place.x, axis.x * 16384.0f, 16.0f, 256.0f);
        barrel->angles.x = swd_turned_within(barrel->angles.x + g->place.x, -6553, 6553);
        swd_turn_in_place(c, g->child);
    }
    swd_turn_in_place(c, gun);
    if (g->what == AIMS) {
        if (0.0078125f > swd_length(c, &axis)) {
            swd_set_timer(c, gun, 45);
            g->phase = 8;
            g->what = SHOOTS;
        }
    } else if (--g->phase) {
        SPEND(53);
    } else {
        g->full_strength ^= 1;
        swd_fire_from(c, &TOWER, gun, g->child, A_MUZZLE + (uint32_t)g->full_strength, m);
        g->phase = 8;
    }
}
static void lower_barrel(kr_ctx *c, uint32_t gun, struct object *g) {
    float *angle = &EDIT(struct object, g->child)->angles.x, back = -*angle;
    if (*angle == 0.0f) {
        swd_is_not_told(c, gun);
        return;
    }
    if (0.0f > *angle) {
        float by = 128.0f > back ? back : 128.0f, faster = g->place.x + 8.0f;
        g->place.x = by > faster ? faster : by;
    } else {
        float by = back > -128.0f ? back : -128.0f, faster = g->place.x - 8.0f;
        g->place.x = faster > by ? faster : by;
    }
    *angle += g->place.x;
    swd_turn_in_place(c, g->child);
}
static uint32_t target_for_tower(kr_ctx *c, const vector *from) {
    uint32_t nearest = 0;
    float least = 36.0f;
    EACH_NODE(node, ALL, 58) {
        const struct object *o = VIEW(struct object, THING_AT(node));
        if (o->kind != A_VEHICLE || !o->strength) continue;
        vector away = {(o->place.x - from->x) * 0.25f, (o->place.y - from->y) * 0.25f, (o->place.z - from->z) * 0.25f};
        if (!(31.0f > o->at.m[13])) continue;
        float distance = swd_squared(c, &away);
        if (least > distance) nearest = THING_AT(node), least = distance;
    }
    return nearest;
}
PORT(8c09bc20) {
    ENTER(0x8c09bc20u);
    FRAME(184);
    uint32_t gun = c->r[4], message = c->r[5];
    struct object *g = EDIT(struct object, gun);
    if (message == TICK) {
        if (g->what > LOWERS_IT) SPEND(18);
        else if (g->what == AIMS || g->what == SHOOTS) aim_tower(c, gun, g);
        else if (g->what == LOWERS_IT) lower_barrel(c, gun, g);
    } else if (message == TIME_IS_UP && g->what == NOBODY) {
        vector place = *VIEW(vector, swd_place_in_world(c, gun));
        uint32_t target = target_for_tower(c, &place);
        if (target) {
            g->what = AIMS;
            g->place = (vector){0.0f, 0.0f, 0.0f};
            g->others[1] = target;
            swd_is_told_now(c, gun);
            swd_set_timer(c, gun, 600);
            *EDIT(vector, IN_FRAME(0)) = place;
            swd_set_volume(c, swd_play(c, *VIEW(uint32_t, SOUNDS), 45, 0, IN_FRAME(0)), 2.0f);
        } else {
            swd_set_timer(c, gun, 8);
        }
    } else if (message == TIME_IS_UP) {
        if (g->what == SHOOTS) {
            g->what = LOWERS_IT;
            swd_set_timer(c, gun, 90);
        } else if (g->what <= LOWERS_IT) {
            g->what = NOBODY;
            swd_is_not_told(c, gun);
            swd_set_timer(c, gun, 60);
        } else {
            SPEND(19);
        }
    }
    c->r[0] = 0;
}

/* 0x8C09C380: the tower */
PORT(8c09c380) {
    ENTER(0x8c09c380u);
    FRAME(12);
    uint32_t tower = c->r[4];
    if (c->r[5] == BEGIN) {
        swd_begin_gun(c, tower, 0x8C09BC20u);
        if (swd_has_movement(c, tower)) EDIT(struct object, tower)->flags |= MOVES;
    } else {
        swd_usual_target(c, tower, c->r[5], c->r[6]);
    }
    c->r[0] = 0;
}

/* ---- tunnels ---------------------------------------------------------------------------------------------------------------------------- */

/* 0x8C09C480: the way through one. It throws a vehicle out at the other end, so that it falls down there. */
#define WALKS(vehicle) ((vehicle)->which == 2 || (vehicle)->which == 9)        /* the AT-ST and the Rancor */
enum { FALLS_IN, IS_IN_TUNNEL, FLIES_OUT };
static void pass_tunnel(kr_ctx *c, uint32_t vehicle, struct vehicle *v, const struct object *p) {
    vector *at = swd_at(vehicle);
    if (p->what == FALLS_IN) {
        matrix m;
        swd_turn_seen_from(c, &v->is.at, &p->at, &m);
        if (WALKS(v)) swd_turn_a_little(c, &v->is.at, 0.0f, (m.m[8] - m.m[2]) * 0.03125f, 0.0f);
        else swd_turn_a_little(c, &v->is.at, -m.m[9] * 0.03125f, (m.m[8] - m.m[2]) * 0.03125f, m.m[1] * 0.03125f);
    } else if (p->what == FLIES_OUT) {
        swd_turn_a_little(c, &v->is.at, v->spin.x, v->spin.y, v->spin.z);
        swd_straighten(c, &v->is.at);
        v->speed.y += *VIEW(float, GRAVITY);
    }
    at->x += v->speed.x;
    at->z += v->speed.z;
    if (p->what == FALLS_IN) {
        if (!(0.625f > fabsf(at->x - p->place.x)) || !(0.625f > fabsf(at->z - p->place.z))) {
            at->x += v->speed.x + v->speed.x;
            at->z += v->speed.z + v->speed.z;
            at->y = v->speed.y * 0.25f + at->y;
            return;
        }
        v->speed.x = v->speed.z = 0.0f;             /* It is over the hole. */
    }
    at->y += v->speed.y;
    at->x += v->speed.x;
    at->z += v->speed.z;
}
static int32_t tunnel(kr_ctx *c, uint32_t passage, uint32_t message) {
    ENTER(0x8c09c480u);
    FRAME(84);
    struct object *p = EDIT(struct object, passage);
    uint32_t vehicle = p->others[0];
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    if (message == TICK) {
        pass_tunnel(c, vehicle, v, p);
        return 0;
    }
    if (message != TIME_IS_UP) return 0;
    switch (p->what++) {
    case FALLS_IN:
        swd_put_in_place(c, vehicle);
        if (v->camera && p->others[1]) {
            struct object *there = EDIT(struct object, p->others[1]);
            there->what = 90;
            there->strength = 256;
            swd_fly_to(c, v->camera, p->others[1], 180, 1);
        }
        v->is.flags |= UNSEEN;
        swd_is_not_told(c, passage);
        swd_set_timer(c, passage, 180);
        break;
    case IS_IN_TUNNEL: {
        v->is.flags &= ~(uint32_t)UNSEEN;
        const float *up = &v->is.at.m[4], *ahead = &v->is.at.m[8];
        v->speed = (vector){(up[0] * 0.5f + ahead[0]) * 0.18626663f, (up[1] * 0.5f + ahead[1]) * 0.18626663f,
                            (up[2] * 0.5f + ahead[2]) * 0.18626663f};
        if (WALKS(v)) {
            v->spin = (vector){0.0f, 0.0f, 0.0f};
            v->is.angles = (vector){0.0f, v->is.angles.y + 32768.0f, 0.0f};
            swd_turn_in_place(c, vehicle);
        } else {
            v->spin = (vector){-0.03125f, 0.0f, 0.0f};
        }
        swd_set_volume(c, swd_play(c, *VIEW(uint32_t, SOUNDS), 26, 0, place_address(vehicle)), 1.5f);
        swd_is_told_now(c, passage);
        swd_set_timer(c, passage, 60);
        break;
    }
    case FLIES_OUT:
        swd_camera_is_back(c, v->camera);
        swd_is_free_again(c, vehicle);
        swd_delete(c, passage);
        return -1;
    }
    return 0;
}
PORT(8c09c480) { c->r[0] = (uint32_t)tunnel(c, c->r[4], c->r[5]); }

/* 0x8C09CB40: a puff of smoke. `place` is how far it goes in a tick. */
PORT(8c09cb40) {
    ENTER(0x8c09cb40u);
    FRAME(4);
    c->r[0] = (uint32_t)swd_flies_on(c, c->r[4], c->r[5], REACHED);
}
static uint32_t make_puff(kr_ctx *c, float size) {
    uint32_t puff = swd_make(c, THE_KIT, 73, sizeof(struct object), WITH_MOVEMENT);
    struct object *p = EDIT(struct object, puff);
    p->flags = IS_TOLD | GONE | FACES_US | MOVES;
    p->kind = A_WEAPON;
    p->strength = 5;
    p->angles.z = (float)swd_random(c);
    p->method = 0x8C09CB40u;
    p->at.m[0] = p->at.m[5] = p->at.m[10] = size;
    return puff;
}
/* What smokes has at the beginning of its place how many ticks it still does. */
static int32_t *ticks_left(uint32_t smoke) { return EDIT(int32_t, own_place_address(smoke)); }

/* 0x8C09CBE0: smoke out of a tunnel, ever less */
static int32_t tunnel_smoke(kr_ctx *c, uint32_t smoke, uint32_t message) {
    ENTER(0x8c09cbe0u);
    FRAME(40);
    struct object *s = EDIT(struct object, smoke);
    if (message == TICK) {
        if (swd_random(c) * 180 / 32768 < *ticks_left(smoke)) {
            uint32_t puff = make_puff(c, 7.0f);
            struct object *p = EDIT(struct object, puff);
            p->at.m[15] = 7.0f;
            const vector *from = PLACE_IN(&s->at);
            vector *at = swd_at(puff);
            at->x = (float)swd_random(c) * 9.1552734e-05f + from->x - 1.5f;
            at->z = (float)swd_random(c) * 9.1552734e-05f + from->z - 1.5f;
            at->y = from->y;
            p->place.y = -((float)swd_random(c) * 7.6293945e-05f + 20.0f) * 0.016666668f;
            swd_enter_lists(c, puff);
        }
        --*ticks_left(smoke);
    } else if (message == TIME_IS_UP && s->what == 0) {
        swd_is_told_now(c, smoke);
        swd_set_timer(c, smoke, 90);
        s->what = 1;
    } else if (message == TIME_IS_UP && s->what == 1) {
        swd_delete_anywhere(c, smoke);
        return -1;
    }
    return 0;
}
PORT(8c09cbe0) { c->r[0] = (uint32_t)tunnel_smoke(c, c->r[4], c->r[5]); }

/* 0x8C09CDC0: a ramp down into the tunnels. There are 38 to 41. Who shoots at one that does not smoke has all of them smoke, and
 * the arena shake. */
enum { FIRST_RAMP = 38, LAST_RAMP = 41 };
static void go_down(kr_ctx *c, uint32_t ramp, uint32_t vehicle) {
    int32_t number = VIEW(struct object, ramp)->number;
    int32_t to = number > 39 ? swd_random(c) * 3 / 32768 + number + 1 : (swd_random(c) & 1) + 40;
    uint32_t passage = swd_make_empty(c, sizeof(struct object));
    if (to > LAST_RAMP) to -= LAST_RAMP - FIRST_RAMP + 1;
    swd_parent(c, ramp);
    swd_take_in(c, passage, vehicle, 0x8C09C480u);
    uint32_t exit = swd_numbered_in_tree(c, to), out = swd_way_out(c, exit, THE_WAY_OUT);
    if (out) {
        struct object *p = EDIT(struct object, passage), *e = EDIT(struct object, exit);
        struct vehicle *v = EDIT(struct vehicle, vehicle);
        matrix m;
        swd_sound_of_passage(c, vehicle);
        swd_comes_out_at(c, vehicle, exit, out);
        swd_piece_in_world(c, &m, ramp, swd_mark_on(c, exit, THE_WAY_IN));      /* They are all the same. */
        p->place = *PLACE_IN(&m);
        vector ahead, side = {p->at.m[0], p->at.m[1], p->at.m[2]};
        swd_direction_to(c, &ahead, PLACE_IN(&v->is.at), &p->place);
        v->speed = (vector){ahead.x * 0.11641665f, ahead.y * 0.11641665f, ahead.z * 0.11641665f};
        float *axes = p->at.m;
        axes[8] = ahead.x, axes[9] = ahead.y, axes[10] = ahead.z;
        swd_cross(c, &side, &ahead, &side);
        axes[4] = side.x, axes[5] = side.y, axes[6] = side.z;
        swd_cross(c, &side, &side, &ahead);
        axes[0] = side.x, axes[1] = side.y, axes[2] = side.z;
        v->spin = (vector){0.0f, 0.0f, 0.0f};
        swd_camera_shall_fly(c, passage, to + 474);
        if (e->what == 0) {
            e->what = 1;
            swd_set_timer(c, exit, 98);
        }
    }
    swd_passes(c, passage);
}
static void shoot_ramp(kr_ctx *c, const struct contact *t, const struct object *shot) {
    if (shot->number >= ONE_END && shot->number <= OTHER_END + 1) {             /* TIE fighters do nothing to them. */
        SPEND(18);
        return;
    }
    if (VIEW(struct object, t->part)->what == 0) {
        swd_growing_quake(c, -21.333334f, 5.5806766f);
        for (int32_t number = FIRST_RAMP; number <= LAST_RAMP; number++) {
            if (number > FIRST_RAMP) SPEND(15);
            uint32_t ramp = swd_numbered_in_tree(c, number);
            if (ramp) swd_send(c, ramp, SPECIAL, 0);
        }
    }
    swd_hurt(c, t->part, (uint16_t)shot->strength);
}
static void make_smoke(kr_ctx *c, uint32_t ramp, struct object *r) {
    r->what = 1;
    uint32_t mark = swd_mark_on(c, ramp, 0x8000u), smoke = mark ? swd_make_empty(c, sizeof(struct object)) : 0;
    if (smoke) {
        struct object *s = EDIT(struct object, smoke);
        swd_piece_in_world(c, &s->at, ramp, mark);
        s->method = 0x8C09CBE0u;
        s->flags = NOT_WITH_TREE | UNSEEN;
        s->kind = A_WEAPON;
        swd_enter_lists(c, smoke);
        s->radius = 13.0f;
        *ticks_left(smoke) = 180;
        swd_set_timer(c, smoke, 180);
    }
    swd_set_timer(c, ramp, 270);
}
PORT(8c09cdc0) {
    ENTER(0x8c09cdc0u);
    FRAME(240);
    uint32_t ramp = c->r[4], argument = c->r[6];
    struct object *r = EDIT(struct object, ramp);
    switch (c->r[5]) {
    case BEGIN:
        swd_hide_marks(c, ramp, 11);
        if (swd_has_movement(c, ramp)) r->flags |= MOVES;
        break;
    case TIME_IS_UP:
        if (r->what == 1) r->what = 0;
        break;
    case TOUCHES: {
        const struct contact *t = VIEW(struct contact, argument);
        const struct object *other = VIEW(struct object, t->other);
        if (swd_is_zone(t->bounds)) {
            if (other->kind == A_VEHICLE && !(other->flags & FROZEN)) go_down(c, ramp, t->other);
        } else if (other->kind == A_SHOT) {
            shoot_ramp(c, t, other);
        } else {
            SPEND(10);
        }
        break;
    }
    case HURT:
        swd_hurt(c, ramp, argument);
        break;
    case WRECKED:
        swd_hide_marks(c, ramp, 11);
        break;
    case SPECIAL:
        make_smoke(c, ramp, r);
        break;
    }
    c->r[0] = 0;
}

/* ---- the exhaust vent -------------------------------------------------------------------------------------------------------------------- */

/* 0x8C09D3A0: the smoke that comes out of it. How long until the next puff is kept in `full_strength`. */
static int32_t vent_smoke(kr_ctx *c, uint32_t smoke, uint32_t message) {
    ENTER(0x8c09d3a0u);
    FRAME(60);
    struct object *s = EDIT(struct object, smoke);
    if (message == TIME_IS_UP) {
        swd_delete_anywhere(c, smoke);
        return -1;
    }
    if (message != TICK) return 0;
    if (--s->full_strength <= 0) {
        uint32_t puff = make_puff(c, 3.0f);
        struct object *p = EDIT(struct object, puff);
        vector from;
        from.x = (float)swd_random(c) * 7.6293945e-05f - 1.25f;
        from.y = (float)swd_random(c) * 7.6293945e-05f - 1.25f;
        from.z = -2.0f;
        swd_turn(c, &s->at, &from, &from);
        const float *m = s->at.m;
        *swd_at(puff) = (vector){m[12] + from.x, m[13] + from.y, m[14] + from.z};
        float speed = -((float)swd_random(c) * 7.6293945e-05f + 9.0f) * 0.016666668f;
        p->place = (vector){m[8] * speed, m[9] * speed, m[10] * speed};
        swd_enter_lists(c, puff);
        if (p->model) *EDIT(uint32_t, p->model + 12u) |= 256;
        s->full_strength = (int16_t)swd_quotient(c, swd_random(c) * 960 / 32768, *ticks_left(smoke) + 10);
    }
    --*ticks_left(smoke);
    return 0;
}
PORT(8c09d3a0) { c->r[0] = (uint32_t)vent_smoke(c, c->r[4], c->r[5]); }

/* 0x8C09D5A0 */
PORT(8c09d5a0) {
    ENTER(0x8c09d5a0u);
    FRAME(88);
    uint32_t vent = c->r[4], argument = c->r[6];
    struct object *v = EDIT(struct object, vent);
    switch (c->r[5]) {
    case BEGIN:
        if (swd_has_movement(c, vent)) v->flags |= MOVES;
        break;
    case TIME_IS_UP:
        if (v->what == 1) v->what = 0;
        break;
    case TOUCHES: {
        const struct contact *t = VIEW(struct contact, argument);
        const struct object *other = VIEW(struct object, t->other);
        if (other->kind != A_SHOT) break;
        if (VIEW(struct object, t->part)->what == 0) swd_send(c, t->part, SPECIAL, 0);
        swd_hurt(c, t->part, (uint16_t)other->strength);
        break;
    }
    case HURT:
        swd_hurt(c, vent, argument);
        break;
    case SPECIAL: {
        v->what = 1;
        uint32_t smoke = swd_make_empty(c, sizeof(struct object));
        struct object *s = EDIT(struct object, smoke);
        s->method = 0x8C09D3A0u;
        s->flags = NOT_WITH_TREE | IS_TOLD | UNSEEN;
        s->kind = A_WEAPON;
        swd_enter_lists(c, smoke);
        swd_copy_blocks(c, &s->at, &v->at, 4);
        s->radius = 1.0f;
        v->full_strength = 1;                       /* It must have been meant for the smoke. */
        *ticks_left(smoke) = 120;
        swd_set_timer(c, smoke, 120);
        swd_set_timer(c, vent, 120);
        break;
    }
    }
    c->r[0] = 0;
}

/* ---- the station, and the bridge --------------------------------------------------------------------------------------------------------- */

/* 0x8C09D700: numbers up to 43 give energy, the others shield. */
static int32_t charger(kr_ctx *c, uint32_t station, uint32_t message, uint32_t argument) {
    ENTER(0x8c09d700u);
    FRAME(36);
    static const struct station_costs costs = {.same = 34, .burst = 20, .used = 20, .other = 26};
    int16_t number = message == HOW_LARGE ? 0 : VIEW(struct object, station)->number;
    if (message != BEGIN) return swd_usual_station(c, station, message, argument, number <= 43, 1, costs);
    if (swd_begin_station(c, station, number <= 43) && number >= 42 && number <= 45) swd_hide_signs(c, station, number <= 43 ? 2 : 1, 1, 54);
    swd_look_full(c, station);
    return 0;
}
PORT(8c09d700) { c->r[0] = (uint32_t)charger(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C09DFE0: a bridge that comes when somebody is there, and goes two seconds after the last one has left */
enum { HAS_GONE, IS_THERE, GOES };                              /* `what` */
static int32_t bridge(kr_ctx *c, uint32_t bridge, uint32_t message, uint32_t argument) {
    ENTER(0x8c09dfe0u);
    FRAME(16);
    struct object *b = EDIT(struct object, bridge);
    switch (message) {
    case BEGIN: {                                   /* Its two parts are seen from as far as all of it. */
        const struct object *child = VIEW(struct object, b->child);
        *EDIT(float, MODEL_RADIUS(VIEW(struct object, child->sibling)->model)) = b->radius;
        *EDIT(float, MODEL_RADIUS(child->model)) = b->radius;
        b->flags &= ~(uint32_t)BOUNDS_HANG_ON;
        swd_begin_movement(c, bridge, 1);
        b->flags |= MOVES;
        b->what = GOES;
        break;
    }
    case TIME_IS_UP:
        if (b->what != IS_THERE) break;
        b->what = GOES;
        swd_begin_movement(c, bridge, 1);
        swd_moves_now(c, bridge);
        break;
    case TOUCHES: {
        const struct contact *t = VIEW(struct contact, argument);
        if (VIEW(struct object, t->other)->kind != A_VEHICLE || !swd_is_zone(t->bounds)) {
            swd_hurt_by_shot(c, t);
            break;
        }
        if (b->what != IS_THERE) {
            b->flags |= BOUNDS_HANG_ON;
            swd_begin_movement(c, bridge, 0);
            if (b->what == HAS_GONE) swd_moves_now(c, bridge);
            b->what = IS_THERE;
        }
        swd_set_timer(c, bridge, 120);
        break;
    }
    case REACHED:
        if (b->flags & MOVES) {
            if (b->what == GOES) {
                b->what = HAS_GONE;
                b->flags &= ~(uint32_t)BOUNDS_HANG_ON;
            }
            swd_moves_no_more(c, bridge);
        }
        return swd_stays_there(c, argument);
    case HURT:
        swd_hurt(c, bridge, argument);
        break;
    case WRECKED:
        if (argument) {
            swd_moves_no_more(c, bridge);
            swd_moves_smoothly(c, bridge);
            b->what = GOES;
        } else {
            swd_no_timer(c, bridge);
            if (b->flags & MOVES) swd_moves_no_more(c, bridge);
            b->what = IS_THERE;
            b->phase = 0;
        }
        break;
    }
    return 0;
}
PORT(8c09dfe0) { c->r[0] = (uint32_t)bridge(c, c->r[4], c->r[5], c->r[6]); }

/* ---- force fields ------------------------------------------------------------------------------------------------------------------------- */

/* A generator holds one up. When it is shot at twice the field turns, and throws whoever goes through it, to the side he came from. */
struct generator {
    struct object is;                               /* `what`: below; `phase`: 1 if it has been shot at */
    struct list in_it;                              /* vehicles. A node's `time`: flags */
};
_Static_assert(sizeof(struct generator) == 180, "a generator");
enum { HOLDS, LETS_THROUGH, THROWS = 10, STOPS, IS_MADE = 255 };
enum { THE_FIELD = 9, THROWING_FIELD = 10 };                    /* numbers of the part */
#define FIELD_METHOD    0x8C09D920u
#define THROWING_METHOD 0x8C09D960u

/* 0x8C09D920: a field that has just come */
PORT(8c09d920) {
    ENTER(0x8c09d920u);
    FRAME(8);
    uint32_t field = c->r[4];
    if (c->r[5] == REACHED) {
        swd_begin_movement(c, field, 0);
        EDIT(struct object, field)->method = 0;
    }
    c->r[0] = 0;
}
/* 0x8C09D960: one that throws, for three seconds */
PORT(8c09d960) {
    ENTER(0x8c09d960u);
    FRAME(16);
    uint32_t field = c->r[4], message = c->r[5];
    struct object *f = EDIT(struct object, field);
    if (message == REACHED && f->what == 0) {
        swd_begin_movement(c, field, 1);
        f->what = 1;
        swd_set_timer(c, field, 180);
    } else if (message == TIME_IS_UP && f->what == 1) {
        uint32_t generator = swd_topmost(c, field);
        swd_begin_movement(c, field, 2);
        EDIT(struct object, generator)->what = STOPS;
        swd_set_timer(c, generator, 16);
        f->method = A_LIGHT;
    }
    c->r[0] = 0;
}

static uint32_t list_of(uint32_t generator) { return generator + (uint32_t)offsetof(struct generator, in_it); }
static void throw_vehicle(kr_ctx *c, uint32_t generator, struct generator *g, uint32_t vehicle) {
    uint32_t node = swd_node_of(c, list_of(generator), vehicle);
    if (!node) {
        node = swd_first_time_in(c, list_of(generator), &g->is.at, vehicle);
        if (VIEW(struct object, vehicle)->number < 0) swd_flash(c, place_address(vehicle), 0x08208020u);
        swd_play(c, SOUNDS_OF(generator), 6, 0, place_address(generator));
        swd_set_timer(c, generator, 30);
    }
    swd_push_along(c, &g->is.at, vehicle, node, 0.058208324f);
}
static void enter_field(kr_ctx *c, uint32_t generator, struct generator *g, uint32_t vehicle) {
    if (g->is.what == HOLDS) {                     /* The field goes away for whoever drives up to it. */
        g->is.what = LETS_THROUGH;
        swd_play(c, SOUNDS_OF(generator), 5, 0, place_address(generator));
        g->is.flags &= ~(uint32_t)BOUNDS_HANG_ON;
        uint32_t field = swd_part(c, generator, THE_FIELD);
        if (field) {
            EDIT(struct object, field)->method = A_LIGHT;
            swd_begin_movement(c, field, 1);
        }
        swd_set_timer(c, generator, 120);
    } else if (g->is.what == LETS_THROUGH) {
        swd_set_timer(c, generator, 120);
    } else if (g->is.what == THROWS) {
        throw_vehicle(c, generator, g, vehicle);
    }
}
static void shoot_generator(kr_ctx *c, uint32_t generator, struct generator *g, const struct contact *t) {
    const struct object *shot = VIEW(struct object, t->other);
    const struct bounds *b = VIEW(struct bounds, t->bounds);
    if (shot->kind != A_SHOT) {
        SPEND(23);
    } else if (g->is.what != HOLDS || b->kind != BOX || b->how != 2) {
        swd_hurt(c, t->part, (uint16_t)shot->strength);
    } else if (g->is.phase == 0) {
        swd_set_timer(c, generator, 60);
        g->is.phase = 1;
    } else {
        g->is.what = THROWS;
        uint32_t field = swd_part(c, generator, THE_FIELD);
        if (!field) {
            SPEND(52);
            return;
        }
        uint32_t mark = swd_mark_on(c, generator, 0x8000u);
        uint32_t other = swd_make(c, g->is.kit, 657, sizeof(struct object), WITH_MOVEMENT);
        swd_take_off(c, field);
        swd_delete(c, field);
        struct object *f = EDIT(struct object, other);
        f->method = THROWING_METHOD;
        f->number = THROWING_FIELD;
        f->flags |= GONE;
        swd_hang_on_piece(c, generator, mark, other);
        swd_moves_now(c, other);
        g->is.flags &= ~(uint32_t)BOUNDS_HANG_ON;
        g->is.phase = 0;
    }
}
static void raise_field(kr_ctx *c, uint32_t generator, struct generator *g) {
    uint32_t field = swd_make(c, g->is.kit, 658, sizeof(struct object), WITH_MOVEMENT);
    uint32_t mark = swd_mark_on(c, generator, 0x8000u);
    struct object *f = EDIT(struct object, field);
    if (g->is.what == STOPS) {
        swd_empty(c, list_of(generator));
    } else {
        f->method = FIELD_METHOD;
        swd_begin_movement(c, field, 2);
    }
    f->number = THE_FIELD;
    f->flags |= GONE;
    swd_hang_on_piece(c, generator, mark, field);
    swd_moves_now(c, field);
    g->is.flags |= BOUNDS_HANG_ON;
    g->is.what = HOLDS;
    g->is.phase = 0;
}
static int32_t generator(kr_ctx *c, uint32_t generator, uint32_t message, uint32_t argument) {
    ENTER(0x8c09da00u);
    FRAME(108);
    struct generator *g = message == HOW_LARGE ? NULL : EDIT(struct generator, generator);
    switch (message) {
    case BEGIN:
        g->is.flags |= BOUNDS_HANG_ON;
        g->in_it = (struct list){list_of(generator) + 4u, 0, list_of(generator)};
        g->is.what = IS_MADE;
        swd_set_timer(c, generator, 1);
        break;
    case TIME_IS_UP:
        switch (g->is.what) {
        case HOLDS:
            g->is.phase = 0;
            break;
        case LETS_THROUGH:
            swd_play(c, SOUNDS_OF(generator), 5, 0, place_address(generator));
            /* fall through */
        case STOPS:
        case IS_MADE:
            raise_field(c, generator, g);
            break;
        case THROWS:
            swd_forget_who_left(c, generator, list_of(generator));
            break;
        default:
            if (g->is.what > STOPS) SPEND(49);
        }
        break;
    case TOUCHES: {
        const struct contact *t = VIEW(struct contact, argument);
        const struct object *other = VIEW(struct object, t->other);
        if (!swd_is_zone(t->bounds)) shoot_generator(c, generator, g, t);
        else if (other->kind == A_VEHICLE && !(other->flags & FROZEN)) enter_field(c, generator, g, t->other);
        break;
    }
    case END:
        swd_empty(c, list_of(generator));
        break;
    case HOW_LARGE:
        return sizeof(struct generator);
    case HURT:
        swd_hurt(c, generator, argument);
        break;
    }
    return 0;
}
PORT(8c09da00) { c->r[0] = (uint32_t)generator(c, c->r[4], c->r[5], c->r[6]); }
