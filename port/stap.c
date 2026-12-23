/* OpenDemolition's port: the STAP. Its special is a beam from its two guns, along which rings fly. Whom it gets to cannot
 * do anything for three seconds, loses what it has picked up, and is hurt in the end.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "effects.h"
#include "match.h"
#include "modules.h"
#include "sound.h"

#include <math.h>

#define IS_SHOCK   0x8C0AED00u                      /* methods */
#define IS_BEAM    0x8C0AEFA0u
#define NO_TURN    0x8C0E8BECu                      /* matrix */
#define SPARKS_FLY 0x8C0DEE88u                      /* vector */
enum { A_GLOW = 1, A_FLASH = 2 };                   /* pieces and sounds of its kit */
enum { SOUND_BEAM = 1, SOUND_SHOCK = 2 };
enum { A_RING = 75, SHOCK_SPARKS = 80 };            /* pieces of all */
#define SHOCK_LIGHT 0x8FFFFFFu
#define LEFT_GUN  0x8010u                           /* marks on the vehicle */
#define RIGHT_GUN 0x8011u

struct beam {
    struct object is;                               /* It hangs on the vehicle. Its place.x and .y are where the guns are in x. */
    uint32_t vehicle, target;
    uint32_t glows[2];                              /* objects at the guns */
    float length;
    vector along;                                   /* follows where the target is, but nothing is done with it */
    uint32_t unknown;
};
_Static_assert(sizeof(struct beam) == 204, "a beam");
enum { GROWS, SHRINKS };                            /* `what` it does */

static uint32_t sounds_of(const struct object *o) { return VIEW(struct kit, o->kit)->sounds; }

/* ---- the shock ------------------------------------------------------------------------------------------------------------------ */

/* Every eighth tick a flash somewhere on one of its sides */
static void flash(kr_ctx *c, uint32_t object, uint32_t vehicle) {
    const struct object *o = VIEW(struct object, object);
    uint32_t light = swd_make(c, o->kit, A_FLASH, sizeof(struct object), WITH_MOVEMENT);
    struct object *l = EDIT(struct object, light);
    EDIT(struct object, l->child)->flags |= FACES_US | FACES_US_AS_IT_IS;
    l->method = A_LIGHT;
    swd_copy_blocks(c, &l->at, VIEW(matrix, NO_TURN), 4);
    swd_somewhere_on(c, vehicle, swd_at(light));
    swd_hang_first(c, vehicle, light);
    swd_moves_now(c, light);
    swd_play(c, sounds_of(o), SOUND_SHOCK, 0, place_address(vehicle));
}

/* 0x8C0AED00: holds a vehicle, which falls and tumbles. `argument` is the vehicle, when it begins. */
static int32_t shock(kr_ctx *c, uint32_t object, uint32_t message, uint32_t argument) {
    ENTER(0x8c0aed00u);
    FRAME(76);
    struct object *o = EDIT(struct object, object);
    uint32_t vehicle = o->others[0];
    if (message == BEGIN) {
        EDIT(struct object, argument)->flags |= FROZEN;
        o->others[0] = argument;
        swd_is_not_told(c, argument);
        swd_is_told_now(c, object);
    } else if (message == TICK) {
        swd_fall(c, vehicle);
        if (o->phase++ & 7) SPEND(22);
        else flash(c, object, vehicle);
    } else if (message == TIME_IS_UP) {
        struct vehicle *v = EDIT(struct vehicle, vehicle);
        v->is.at.m[13] -= v->hover;
        swd_is_told_now(c, vehicle);
        v->is.flags &= ~(uint32_t)FROZEN;
        swd_hit_by(c, vehicle, o->others[1], (uint16_t)o->strength, 50, 3, VIEW(vector, NOWHERE));
        swd_delete(c, object);
        return -1;
    }
    return 0;
}
PORT(8c0aed00) { c->r[0] = (uint32_t)shock(c, c->r[4], c->r[5], c->r[6]); }

/* ---- the beam ------------------------------------------------------------------------------------------------------------------- */

/* Where the target is from the vehicle, no farther to a side, up or down than ahead. Returns how far it is away. */
static float aim(kr_ctx *c, uint32_t beam, vector *ahead) {
    uint32_t target = VIEW(struct beam, beam)->target;
    *ahead = (vector){0.0f, 0.0f, 1.0f};
    if (!target) return 10.0f;
    vector to;
    uint32_t from = swd_in_world(c, swd_parent(c, beam));
    swd_place_back(c, VIEW(matrix, from), PLACE_IN(&VIEW(struct object, target)->at), &to);
    float far = swd_direction(c, &to, ahead);
    if (0.0f > ahead->z) {
        ahead->z = 1.0f;
        swd_unit_of(c, ahead, ahead);
    }
    if (fabsf(ahead->x) > ahead->z) ahead->x = 0.0f > ahead->x ? -ahead->z : ahead->z;
    if (fabsf(ahead->y) > ahead->z) ahead->y = 0.0f > ahead->y ? -ahead->z : ahead->z;
    return far;
}

static void hit(kr_ctx *c, const struct beam *b) {
    uint32_t target = b->target, held = swd_make_with_method(c, IS_SHOCK, b->is.kit, NONE, 0);
    const struct object *t = VIEW(struct object, target);
    struct object *h = EDIT(struct object, held);
    h->others[1] = b->vehicle;
    h->strength = b->is.strength;
    swd_send(c, held, BEGIN, target);
    swd_set_timer(c, held, 180);
    if (t->number < 0) swd_rumble_once(c, ~t->number, 180);
    swd_flash(c, place_address(target), SHOCK_LIGHT);
    swd_sparks(c, target + (uint32_t)offsetof(struct object, at), SPARKS_FLY, SHOCK_SPARKS, 32, 1);
    swd_drop_helper(c, target);
    swd_end_power(c, target);
}

/* Every other tick a ring begins at one of the guns, and flies to the end of the beam. */
static void move_rings(kr_ctx *c, uint32_t beam) {
    struct beam *b = EDIT(struct beam, beam);
    for (uint32_t ring = b->is.child; ring;) {
        struct object *r = EDIT(struct object, ring);
        r->at.m[14] += r->place.x;
        if (r->at.m[14] > b->length) {
            swd_take_off(c, ring);
            swd_free_objects(c, ring);
        }
        ring = r->sibling;                          /* 0 now if it was one that is gone: the others wait for the next tick */
        if (ring) SPEND(19);
    }
    if (++b->is.phase & 1) return;
    uint32_t ring = swd_make(c, *VIEW(uint32_t, KITS), A_RING, sizeof(struct object), WITH_MOVEMENT);
    struct object *r = EDIT(struct object, ring);
    swd_copy_blocks(c, &r->at, VIEW(matrix, NO_TURN), 4);
    float aside = (float)swd_random(c) * 3.814697265625e-06f;
    r->at.m[12] = (b->is.phase & 2 ? b->is.place.x : b->is.place.y) + aside - 0.0625f;
    r->at.m[13] = (float)swd_random(c) * 3.814697265625e-06f - 0.0625f;
    r->place.x = (float)swd_random(c) * 4.263305072527146e-06f + 0.06984999030828476f;
    r->flags |= FACES_US | FACES_US_AS_IT_IS;
    swd_hang_first(c, beam, ring);
}

static int32_t tick(kr_ctx *c, uint32_t beam) {
    struct beam *b = EDIT(struct beam, beam);
    vector ahead;
    float far = aim(c, beam, &ahead);
    b->along.x += (ahead.x - b->along.x) * 0.125f;
    b->along.y += (ahead.y - b->along.y) * 0.125f;
    b->along.z += (ahead.z - b->along.z) * 0.125f;
    if (b->is.what == GROWS && far > b->length) {
        float step = far - b->length;
        b->length += 0.11641664803028107f > step ? step : 0.11641664803028107f;
    } else if (b->is.what <= SHRINKS) {
        if (b->is.what == GROWS) {
            if (b->target && !(VIEW(struct object, b->target)->flags & FROZEN)) hit(c, b);
            b->is.what++;
        }
        swd_set_pitch(c, b->is.sound, b->length / far);
        b->length -= 0.18626663088798523f;
        if (0.0f > b->length) {
            swd_delete_part(c, b->glows[0]);
            swd_delete_part(c, b->glows[1]);
            swd_delete_part(c, beam);
            return -1;
        }
    }
    if (b->length > 10.0f) b->is.what = SHRINKS;
    swd_face(c, &b->is.at, &ahead);
    move_rings(c, beam);
    return 0;
}

static uint32_t make_glow(kr_ctx *c, uint32_t kit, uint32_t vehicle, uint32_t mark) {
    uint32_t glow = swd_make(c, kit, A_GLOW, sizeof(struct object), WITH_MOVEMENT);
    struct object *g = EDIT(struct object, glow);
    g->flags = FACES_US | FACES_US_AS_IT_IS;
    swd_copy_blocks(c, &g->at, VIEW(matrix, NO_TURN), 4);
    swd_hang_on_piece(c, vehicle, mark, glow);
    return glow;
}

static void begin_beam(kr_ctx *c, uint32_t beam, uint32_t vehicle) {
    struct beam *b = EDIT(struct beam, beam);
    const struct vehicle *v = VIEW(struct vehicle, vehicle);
    b->vehicle = vehicle;
    uint32_t left = swd_mark_on(c, vehicle, LEFT_GUN), right = swd_mark_on(c, vehicle, RIGHT_GUN);
    const vector *l = &VIEW(struct piece, left)->place, *r = &VIEW(struct piece, right)->place;
    swd_hang_last(c, vehicle, beam);
    swd_copy_blocks(c, &b->is.at, VIEW(matrix, NO_TURN), 4);
    *swd_at(beam) = (vector){0.0f, l->y, r->z};
    b->is.place.x = l->x;
    b->is.place.y = r->x;
    b->is.strength = v->special_strength;
    b->target = v->target;
    b->along = (vector){0.0f, 0.0f, 1.0f};
    b->is.sound = (uint8_t)swd_play(c, sounds_of(&b->is), SOUND_BEAM, 0, place_address(vehicle));
    swd_moves_now(c, beam);
    swd_is_told_now(c, beam);
    swd_set_timer(c, beam, 300);
    b->glows[0] = make_glow(c, b->is.kit, vehicle, left);
    b->glows[1] = make_glow(c, b->is.kit, vehicle, right);
}

/* 0x8C0AEFA0: `argument` is the vehicle, when it begins. */
static int32_t beam(kr_ctx *c, uint32_t object, uint32_t message, uint32_t argument) {
    ENTER(0x8c0aefa0u);
    FRAME(76);
    switch (message) {
    case HOW_LARGE:
        return sizeof(struct beam);
    case BEGIN:
        begin_beam(c, object, argument);
        return 0;
    case TICK:
        return tick(c, object);
    case TIME_IS_UP:
        EDIT(struct object, object)->what = SHRINKS;
        return 0;
    case END:
        swd_stop_sound(c, VIEW(struct object, object)->sound);
        return 0;
    }
    return 0;
}
PORT(8c0aefa0) { c->r[0] = (uint32_t)beam(c, c->r[4], c->r[5], c->r[6]); }

/* ---- the vehicle ----------------------------------------------------------------------------------------------------------------- */

/* 0x8C0AF560: how it drives */
static void drive(kr_ctx *c, uint32_t vehicle) {
    ENTER(0x8c0af560u);
    FRAME(136);
    swd_hop(c, vehicle, &(struct way_to_hop){.levels = 0.0078125f});
}
PORT(8c0af560) { drive(c, c->r[4]); }

/* 0x8C0AFA20 */
static int32_t stap(kr_ctx *c, uint32_t vehicle, uint32_t message, uint32_t argument) {
    ENTER(0x8c0afa20u);
    FRAME(32);
    switch (message) {
    case MAKE: {
        uint32_t made = swd_make(c, vehicle, 0, WITHOUT_FEET + sizeof(struct strut), WITH_MOVEMENT);
        swd_set_make(c, made, MAKE_OF(STAP));
        swd_make_strut(c, made, 256);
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
        swd_send(c, swd_make_with_method(c, IS_BEAM, VIEW(struct object, vehicle)->kit, NONE, 0), BEGIN, vehicle);
        return 0;
    case WOULD_HIT: {
        vector to = swd_target_from(c, argument);
        return swd_is_ahead(&to, 5.0f, 3);
    }
    }
    return swd_usual_answer(c, vehicle, message, argument);
}
PORT(8c0afa20) { c->r[0] = (uint32_t)stap(c, c->r[4], c->r[5], c->r[6]); }
