/* OpenDemolition's port: the Podracer. Its two engines pull a cockpit on two ropes, which swings behind them and can be hit
 * by itself. Its special is a field between the engines, which shrink away meanwhile: it flies to its target by itself,
 * and whoever touches it is hurt.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "camera.h"
#include "effects.h"
#include "match.h"
#include "modules.h"
#include "sound.h"
#include "terrain.h"

#include <math.h>

#define IS_FIELD   0x8C0ACAC0u                      /* methods */
#define IS_COCKPIT 0x8C0ADB20u
#define HURTS      0x8C08EA80u                      /* effects.c */
#define NO_TURN    0x8C0E8BECu                      /* matrix */
#define SPARKS_FLY 0x8C0DEE60u                      /* vector */
enum { A_SPARK = 1, A_FLASH = 2, A_WAVE = 3 };      /* pieces of its kit, but for what sparks */
enum { FIELD_SPARKS = 79 };
enum { SOUND_WAVE = 1, SOUND_FIELD = 2 };           /* of its own, and one of all */
enum { SOUND_FIELD_HITS = 60 };
#define FIELD_LIGHT 0x800FF00u

/* What is behind the vehicle. The cockpit is an object like a vehicle, as far as it flies and turns. */
struct behind {
    uint32_t engines[2];                            /* objects, all of these */
    uint32_t ropes[2];                              /* They hang on the cockpit. */
    uint32_t cockpit;
    vector ends[2];                                 /* where each rope ends, seen from its engine */
};
_Static_assert(sizeof(struct behind) == 380 - 336, "what is behind a Podracer");
#define ROPE 3.0f                                   /* how long it is */
#define BYTES_OF_COCKPIT ((uint32_t)offsetof(struct vehicle, steer))

static const matrix *at_of(uint32_t object) { return &VIEW(struct object, object)->at; }

/* ---- the cockpit ---------------------------------------------------------------------------------------------------------------- */

static uint32_t make_cockpit(kr_ctx *c, uint32_t vehicle) {
    const struct object *v = VIEW(struct object, vehicle);
    uint32_t cockpit = swd_resize(c, swd_part(c, vehicle, 2), BYTES_OF_COCKPIT);
    EDIT(struct behind, BEHIND(vehicle))->cockpit = cockpit;
    swd_note_bounds(c, vehicle);
    struct vehicle *p = EDIT(struct vehicle, cockpit);
    p->is.number = v->number;
    p->is.kind = 9;
    p->is.strength = v->strength;
    p->is.flags = HAS_SHADOW;
    swd_give_shadow(c, cockpit);
    p->speed = p->spin = (vector){0.0f, 0.0f, 0.0f};
    p->light = (vector){0.0244140625f, 0.0068359375f, 0.01171875f};
    p->mass = 3.0f;
    p->is.method = IS_COCKPIT;
    return cockpit;
}

/* 0x8C0ADB20: it bumps into something, which can break. It bounces off what does not. */
static int32_t cockpit(kr_ctx *c, uint32_t object, uint32_t message, uint32_t argument) {
    ENTER(0x8c0adb20u);
    FRAME(20);
    struct vehicle *p = EDIT(struct vehicle, object);
    if (message == END) swd_free_shadow(c, p->is.shadow);
    if (message != TOUCHES) return 0;
    uint32_t other = VIEW(struct contact, argument)->other;
    swd_find_touch(c, object, argument);
    const struct touch *t = VIEW(struct touch, argument);
    float away = (p->speed.z * t->normal.z + (p->speed.x * t->normal.x + p->speed.y * t->normal.y)) * 0.5f;
    if (!(0.0f > away) || swd_send(c, other, HURT, (uint32_t)whole(-away * (p->mass * 4.0f)))) return 0;
    float back = -(t->away * 0.03125f + away);
    p->speed.x += t->normal.x * back;
    p->speed.y += t->normal.y * back;
    p->speed.z += t->normal.z * back;
    return 0;
}
PORT(8c0adb20) { c->r[0] = (uint32_t)cockpit(c, c->r[4], c->r[5], c->r[6]); }

/* Where it is in the world after a tick of the vehicle, before which it was at `at` */
static void pull_cockpit(kr_ctx *c, uint32_t vehicle, vector at) {
    const struct vehicle *v = VIEW(struct vehicle, vehicle);
    const struct behind *b = VIEW(struct behind, BEHIND(vehicle));
    struct vehicle *p = EDIT(struct vehicle, b->cockpit);
    vector normal, seen, unit, to;
    uint32_t kind;
    float above = swd_height_under(c, vehicle, &at, &normal, &kind) - at.y - 0.9375f;
    if (above > 0.0f) {
        float most = *VIEW(float, GRAVITY);
        p->speed.y += most > above ? above : most;
    } else {
        p->speed.y += above * 0.0078125f - p->speed.y * 0.015625f;
    }
    at.x += p->speed.x;
    at.y += p->speed.y;
    at.z += p->speed.z;

    /* It is as far from the engines as the ropes are long, and swings back behind them. */
    swd_place_back(c, &v->is.at, &at, &seen);
    float far = swd_direction(c, &seen, &unit);
    swd_turn(c, &v->is.at, &unit, &to);
    at.x += to.x * (ROPE - far);
    at.y += to.y * (ROPE - far);
    at.z += to.z * (ROPE - far);
    float aside = 0.0f > seen.z ? seen.x : 0.0f > seen.x ? -3.0f : 3.0f;
    vector swings = {aside * 0.015625f * unit.z, 0.0f, -aside * 0.015625f * unit.x};
    swd_turn(c, &v->is.at, &swings, &swings);
    p->speed.x += to.x * 0.015625f * (ROPE - far) + swings.x;
    p->speed.z += to.z * 0.015625f * (ROPE - far) + swings.z;
    p->speed.y += to.y * 0.015625f * (ROPE - far);

    vector back = {-unit.x, -unit.y, -unit.z}, up = {unit.x, -2.0f, 0.0f};
    swd_unit_of(c, &up, &up);
    swd_stand_along(c, &p->is.at, &back, &up);
    swd_place_back(c, &v->is.at, &at, swd_at(b->cockpit));
    p->speed.x -= p->speed.x * 0.015625f;
    p->speed.y -= p->speed.y * 0.015625f;
    p->speed.z -= p->speed.z * 0.015625f;
    for (int i = 0; i < 2; i++) {
        vector end;
        swd_place(c, at_of(b->engines[i]), &b->ends[i], &end);
        swd_place_back(c, &p->is.at, &end, &end);
        swd_direction_to(c, &unit, PLACE_IN(at_of(b->ropes[i])), &end);
        swd_face(c, &EDIT(struct object, b->ropes[i])->at, &unit);
    }
}

/* 0x8C0AD1E0: how it drives */
static void drive(kr_ctx *c, uint32_t vehicle) {
    ENTER(0x8c0ad1e0u);
    FRAME(340);
    static const struct way_to_glide how = {.hover = 0.9375f, .steep = -0.75f, .slows = 0.03125f, .lifts = 1.0f / 48.0f,
                                            .nose = 1.0f / 8192.0f, .softly = 1, .leans = 0.015625f, .cycles = 175};
    const struct vehicle *v = VIEW(struct vehicle, vehicle);
    const struct behind *b = VIEW(struct behind, BEHIND(vehicle));
    if (!v->is.bounds) return;                      /* The field has them for now. */
    vector at;
    swd_place(c, &v->is.at, PLACE_IN(at_of(b->cockpit)), &at);
    swd_glide(c, vehicle, &how);
    struct object *left = EDIT(struct object, b->engines[0]), *right = EDIT(struct object, b->engines[1]);
    left->angles.z += (v->steer * v->turns - left->angles.z) * 0.0625f;
    right->angles.z = left->angles.z;
    swd_turn_in_place(c, b->engines[0]);
    swd_turn_in_place(c, b->engines[1]);
    pull_cockpit(c, vehicle, at);
}
PORT(8c0ad1e0) { drive(c, c->r[4]); }

/* ---- the field ------------------------------------------------------------------------------------------------------------------ */

struct field {
    struct object is;                               /* Its `what` counts how often its movement has ended. `phase` has a bit for */
    uint32_t vehicle, target;                       /* each of the last ticks in which it has touched a vehicle. */
    uint32_t sparks[2];                             /* objects where the engines are */
    float size;                                     /* of the engines */
    uint32_t ticks;
};
_Static_assert(sizeof(struct field) == 192, "a field");

static void size_engines(kr_ctx *c, struct field *f, float size) {
    f->size = size;
    const vector by = {size, size, size};
    const struct behind *b = VIEW(struct behind, BEHIND(f->vehicle));
    for (int i = 0; i < 2; i++) {
        matrix *at = &EDIT(struct object, b->engines[i])->at;
        swd_put_in_place(c, b->engines[i]);
        swd_stretched(c, at, &by, at);
    }
}

static void begin_field(kr_ctx *c, uint32_t field, uint32_t vehicle) {
    struct field *f = EDIT(struct field, field);
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    const struct behind *b = VIEW(struct behind, BEHIND(vehicle));
    uint32_t kit = v->is.kit;
    swd_copy_blocks(c, &f->is.at, VIEW(matrix, NO_TURN), 4);
    f->is.bounds = v->is.bounds;
    v->is.bounds = 0;
    swd_hang_last(c, vehicle, field);
    swd_moves_now(c, field);
    swd_is_told_now(c, field);
    f->vehicle = vehicle;
    f->size = 1.0f;
    f->target = v->target;
    for (int i = 0; i < 2; i++) {
        uint32_t spark = f->sparks[i] = swd_make(c, kit, A_SPARK, sizeof(struct object), WITH_MOVEMENT);
        const vector *mark = &VIEW(struct piece, swd_mark_on(c, b->engines[i], 0x801Fu))->place;
        swd_copy_blocks(c, &EDIT(struct object, spark)->at, VIEW(matrix, NO_TURN), 4);
        const vector *engine = PLACE_IN(at_of(b->engines[i]));
        *swd_at(spark) = (vector){engine->x + mark->x, engine->y + mark->y, engine->z + mark->z};
        swd_hang_first(c, field, spark);
    }
    swd_is_not_told(c, vehicle);
    v->is.flags |= FROZEN;
    swd_play(c, VIEW(struct kit, kit)->sounds, SOUND_FIELD, FOLLOWS, place_address(vehicle));
    if (v->is.number < 0) swd_rumble_once(c, ~v->is.number, 60);
}

/* It flies low, and turns to its target. */
static void fly(kr_ctx *c, const struct field *f) {
    struct vehicle *v = EDIT(struct vehicle, f->vehicle);
    float *at = &v->is.at.m[12];
    const float *ahead = &v->is.at.m[8];
    vector normal, to;
    float height = swd_height_under(c, f->vehicle, PLACE_IN(&v->is.at), &normal, NULL) - v->hover - 0.703125f;
    if (at[1] > height) at[1] = height;
    v->speed.x += ahead[0] * 0.04656665772199631f - v->speed.x * 0.0625f;
    v->speed.z += ahead[2] * 0.04656665772199631f - v->speed.z * 0.0625f;
    v->speed.y += (height - at[1]) * 0.0078125f - v->speed.y * 0.0625f;
    if (!f->target) return;
    swd_place_back(c, &v->is.at, &VIEW(struct object, f->target)->place, &to);
    v->spin.x -= v->spin.x * 0.0625f;
    v->spin.z -= v->spin.z * 0.0625f;
    v->spin.y += (float)swd_angle(c, to.x, to.z) * 2.384185791015625e-07f - v->spin.y * 0.0625f;
}

/* Every other tick it flashes, and four times a second a wave goes out from it. */
static void show_field(kr_ctx *c, const struct field *f) {
    const struct vehicle *v = VIEW(struct vehicle, f->vehicle);
    if (f->ticks & 1) {
        uint32_t flash = swd_make(c, f->is.kit, A_FLASH, sizeof(struct object), WITH_MOVEMENT);
        struct object *o = EDIT(struct object, flash);
        o->flags = GONE | MOVES;
        o->method = A_SPLASH;
        uint32_t from = swd_in_world(c, f->sparks[f->ticks >> 1 & 1]);
        swd_copy_blocks(c, &o->at, VIEW(matrix, from), 4);
        swd_enter_second(c, flash);
        return;
    }
    if (f->ticks & 15) {
        SPEND(6);
        return;
    }
    uint32_t wave = swd_make(c, f->is.kit, A_WAVE, sizeof(struct shot), WITH_MOVEMENT);
    struct shot *s = EDIT(struct shot, wave);
    s->is.number = v->is.number;
    s->is.kind = A_SHOT;
    s->is.flags |= FROM_WEAPON | FROM_SPECIAL | HAS_OWNER | STAYS | NOT_WITH_TREE | MOVES;
    s->is.method = HURTS;
    s->is.strength = (int16_t)whole(0.5f * (swd_root(c, (float)((uint16_t)v->special_strength * 8 + 1)) - 1.0f));
    swd_copy_blocks(c, &s->is.at, &v->is.at, 4);
    s->owner = f->vehicle;
    swd_enter_lists(c, wave);
    swd_play(c, VIEW(struct kit, f->is.kit)->sounds, SOUND_WAVE, 0, place_address(f->vehicle));
}

static int32_t tick_field(kr_ctx *c, uint32_t field) {
    struct field *f = EDIT(struct field, field);
    struct vehicle *v = EDIT(struct vehicle, f->vehicle);
    swd_drift(c, f->vehicle);
    f->ticks++;
    f->is.phase = (uint8_t)(f->is.phase << 1);
    if (VIEW(struct ground, swd_ground_of_cell_at(c, v->is.at.m[12], v->is.at.m[14]))->what == GROUND_EDGE)
        swd_back_from_edge(c, f->vehicle);
    if ((int8_t)f->is.what <= 2) {
        if (f->size > 0.0f) size_engines(c, f, f->size - 0.0625f > 0.0f ? f->size - 0.0625f : 0.0f);
        fly(c, f);
        show_field(c, f);
        return 0;
    }
    if (1.0f > f->size) {
        size_engines(c, f, 1.0f > 0.0625f + f->size ? 0.0625f + f->size : 1.0f);
        return 0;
    }
    v->is.bounds = f->is.bounds;
    v->is.flags &= ~(uint32_t)(FROZEN | ON_ITS_WAY | BOUNDS_HANG_ON | GONE);
    swd_is_told_now(c, f->vehicle);
    swd_delete_part(c, field);
    return -1;
}

/* 0x8C0ACAC0 */
static int32_t field(kr_ctx *c, uint32_t object, uint32_t message, uint32_t argument) {
    ENTER(0x8c0acac0u);
    FRAME(120);
    struct field *f = EDIT(struct field, object);
    switch (message) {
    case HOW_LARGE:
        return sizeof(struct field);
    case BEGIN:
        begin_field(c, object, argument);
        return 0;
    case TICK:
        return tick_field(c, object);
    case REACHED: {
        int8_t times = (int8_t)f->is.what++;
        if (times == 0) {
            swd_begin_movement(c, object, 1);
            swd_note_bounds(c, f->vehicle);
        } else if (times < 0) {
            SPEND(52);
        } else if (times == 10) {
            swd_begin_movement(c, object, 2);
        } else if (times == 11) {
            swd_moves_no_more(c, object);
            return -2;
        }
        return 0;
    }
    case TOUCHES: {
        uint32_t other = VIEW(struct contact, argument)->other;
        if (VIEW(struct object, other)->kind != A_VEHICLE) {
            SPEND(79);
            return 0;
        }
        if (!(f->is.phase & 3)) {
            uint32_t from = swd_in_world(c, object), at = from + 48u;
            swd_shake(c, at, 0);
            swd_flash(c, at, FIELD_LIGHT);
            swd_sparks(c, from, SPARKS_FLY, FIELD_SPARKS, 16, 1);
            swd_play(c, *VIEW(uint32_t, SOUNDS), SOUND_FIELD_HITS, 0, at);
            uint16_t strength = (uint16_t)VIEW(struct vehicle, f->vehicle)->special_strength;
            swd_hit_by(c, other, f->vehicle, strength, 50, 3, VIEW(vector, NOWHERE));
        }
        f->is.phase |= 1;
        return -1;
    }
    }
    return 0;
}
PORT(8c0acac0) { c->r[0] = (uint32_t)field(c, c->r[4], c->r[5], c->r[6]); }

/* ---- the vehicle ----------------------------------------------------------------------------------------------------------------- */

static void begin(kr_ctx *c, uint32_t vehicle) {
    struct behind *b = EDIT(struct behind, BEHIND(vehicle));
    swd_begin_vehicle(c, vehicle);
    EDIT(struct object, vehicle)->flags |= A_TARGET;
    swd_start_engine(c, vehicle);
    b->engines[0] = swd_part(c, vehicle, 0);
    b->engines[1] = swd_part(c, vehicle, 1);
    uint32_t cockpit = make_cockpit(c, vehicle);
    b->ropes[0] = swd_part(c, cockpit, 0);
    b->ropes[1] = swd_part(c, cockpit, 1);
    for (int i = 0; i < 2; i++) {
        const vector *end = &VIEW(struct piece, swd_mark_on(c, b->ropes[i], 0x8000u))->place;
        swd_place(c, at_of(b->ropes[i]), end, &b->ends[i]);
    }
    for (int i = 0; i < 2; i++) swd_place(c, at_of(cockpit), &b->ends[i], &b->ends[i]);
    for (int i = 0; i < 2; i++) swd_place_back(c, at_of(b->engines[i]), &b->ends[i], &b->ends[i]);
}

/* 0x8C0ADC20 */
static int32_t podracer(kr_ctx *c, uint32_t vehicle, uint32_t message, uint32_t argument) {
    ENTER(0x8c0adc20u);
    FRAME(52);
    const struct vehicle *v = VIEW(struct vehicle, vehicle);
    switch (message) {
    case MAKE:
        return (int32_t)swd_set_make(c, swd_make(c, vehicle, 0, WITHOUT_FEET + sizeof(struct behind), WITH_MOVEMENT), MAKE_OF(PODRACER));
    case BEGIN:
        begin(c, vehicle);
        return 0;
    case HAS_CAMERA: {
        struct camera *k = EDIT(struct camera, argument);
        k->away = 5.75f;
        k->up = -1820.0f;
        k->down = 0.0f;
        return 0;
    }
    case TICK: {
        drive(c, vehicle);
        uint32_t wishes = swd_live(c, vehicle, argument);
        if (argument) swd_engine_sounds(c, vehicle, wishes);
        else SPEND(77);
        return 0;
    }
    case SPECIAL:
        if (v->is.flags & FROZEN) SPEND(7);
        else swd_send(c, swd_make_with_method(c, IS_FIELD, v->is.kit, NONE, 0), BEGIN, vehicle);
        return 0;
    case WOULD_HIT: {
        vector to = swd_target_from(c, argument);
        return swd_is_ahead(&to, 10.0f, 8) && 0.0078125f > VIEW(struct vehicle, argument)->spin.y;
    }
    case TOUCHES: {
        int32_t answer = swd_tell_part(c, vehicle, argument);
        return answer ? answer : swd_touch(c, vehicle, vehicle, argument);
    }
    case DESTROYED:
        if (v->camera) EDIT(struct camera, v->camera)->vehicle = vehicle;
        return 0;
    }
    return swd_usual_answer(c, vehicle, message, argument);
}
PORT(8c0adc20) { c->r[0] = (uint32_t)podracer(c, c->r[4], c->r[5], c->r[6]); }
