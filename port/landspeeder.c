/* OpenDemolition's port: the Landspeeder. Its special is a row of rings that fly ahead. Whom one hits is held in a bubble
 * for two seconds, swells and shrinks, and rises a little.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "effects.h"
#include "match.h"
#include "modules.h"
#include "sound.h"
#include "terrain.h"

#define IS_BUBBLE 0x8C0AC1E0u                       /* methods */
#define IS_RING   0x8C0AC420u
#define ABOVE_GUN 0x8C0DEE44u                       /* vector */
#define NO_TURN   0x8C0E8BECu                       /* matrix */
enum { A_RING = 1 };                                /* piece */
enum { SOUND_RING = 46, SOUND_RING_ENDS = 62 };
enum { RING_BURSTS = 87 };                          /* effect */
#define RING_LIGHT 0x8104080u

/* ---- the bubble ------------------------------------------------------------------------------------------------------------------ */

static float swelling(int32_t ticks) { return kr_turn_sine((uint32_t)whole((float)(ticks * 0x2000)) & 0xFFFFu); }

/* 0x8C0AC1E0: `argument` is the vehicle, when it begins. It keeps how that stands without the swelling, and counts in its
 * number. */
static int32_t bubble(kr_ctx *c, uint32_t object, uint32_t message, uint32_t argument) {
    ENTER(0x8c0ac1e0u);
    FRAME(100);
    struct object *o = EDIT(struct object, object);
    if (message == BEGIN) {
        struct object *v = EDIT(struct object, argument);
        swd_copy_blocks(c, &o->at, &v->at, 4);
        v->flags |= FROZEN;
        o->others[0] = argument;
        swd_is_not_told(c, argument);
        if (v->number < 0) swd_rumble_softly(c, ~v->number, 128, 128, 8);
        swd_is_told_now(c, object);
        return 0;
    }
    if (message != TICK) return 0;
    uint32_t vehicle = o->others[0];
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    v->speed.x -= v->speed.x * 0.125f;
    v->speed.y -= v->speed.y * 0.125f;
    v->speed.z -= v->speed.z * 0.125f;
    v->spin.x -= v->spin.x * 0.03125f;
    v->spin.y -= v->spin.y * 0.03125f;
    v->spin.z -= v->spin.z * 0.03125f;
    swd_copy_blocks(c, &v->is.at, &o->at, 4);
    swd_fall(c, vehicle);
    v->is.at.m[13] -= 0.016298331320285797f;
    if (v->is.strength) swd_live(c, vehicle, argument);
    swd_copy_blocks(c, &o->at, &v->is.at, 4);
    if (argument) {
        matrix swell;
        swd_copy_blocks(c, &swell, VIEW(matrix, NO_TURN), 4);
        swell.m[0] = swell.m[10] = swelling(o->number) * 0.125f + 1.0f;
        int32_t later = o->number - 4;
        swell.m[5] = 0.125f * swelling(later < 0 ? 0 : later > 120 ? 120 : later) + 1.0f;
        swd_turn_own(c, &v->is.at, &swell);
    }
    if (++o->number != 128) return 0;
    swd_is_told_now(c, vehicle);
    v->is.flags &= ~(uint32_t)FROZEN;
    swd_delete_with_shadow(c, object);
    return -1;
}
PORT(8c0ac1e0) { c->r[0] = (uint32_t)bubble(c, c->r[4], c->r[5], c->r[6]); }

/* ---- the rings --------------------------------------------------------------------------------------------------------------------- */

/* A ring where the gun is */
static uint32_t make_ring(kr_ctx *c, uint32_t vehicle) {
    const struct vehicle *v = VIEW(struct vehicle, vehicle);
    uint32_t ring = swd_make(c, v->is.kit, A_RING, sizeof(struct shot), WITH_MOVEMENT);
    matrix *at = &EDIT(struct object, ring)->at;
    uint32_t gun = swd_in_world(c, v->gun);
    swd_copy_blocks(c, at, VIEW(matrix, gun), 4);
    swd_place(c, at, VIEW(vector, ABOVE_GUN), (vector *)(void *)&at->m[12]);
    return ring;
}

/* 0x8C0AC420: it grows as it flies. The first one hurts, and two more follow it that do not: every quarter of a second it
 * makes one. */
static int32_t ring(kr_ctx *c, uint32_t object, uint32_t message, uint32_t argument) {
    ENTER(0x8c0ac420u);
    FRAME(20);
    struct shot *s = EDIT(struct shot, object);
    float *at = &s->is.at.m[12];
    if (message == TICK) {
        at[0] += s->flies.x;
        at[1] += s->flies.y;
        at[2] += s->flies.z;
        struct object *seen = EDIT(struct object, s->is.child);
        seen->at.m[0] = seen->at.m[5] = (float)s->left * 0.125f + 0.5f;
        if (++s->left != 64) {
            if (swd_height_at(c, at[0], at[2]) > at[1]) {
                SPEND(66);
                return 0;
            }
            swd_play(c, *VIEW(uint32_t, SOUNDS), SOUND_RING_ENDS, A_LITTLE_OFF, place_address(object));
            swd_destroy(c, object, 1);
            return -1;
        }
    } else if (message == TIME_IS_UP) {
        uint32_t next = make_ring(c, s->owner);
        struct shot *n = EDIT(struct shot, next);
        n->is.flags = IS_TOLD | GONE | MOVES;
        n->is.method = IS_RING;
        n->flies = s->flies;
        swd_enter_lists(c, next);
        swd_play(c, *VIEW(uint32_t, SOUNDS), SOUND_RING, 0, place_address(next));
        if ((int8_t)++s->is.what <= 1) swd_set_timer(c, object, 16);
        return 0;
    } else if (message == TOUCHES) {
        if (!swd_shot_hits(c, object, VIEW(struct contact, argument), RING_BURSTS, SOUND_RING_ENDS)) return 0;
        uint32_t other = VIEW(struct contact, argument)->other;
        const struct object *o = VIEW(struct object, other);
        if (o->kind == A_VEHICLE && o->strength && !(o->flags & FROZEN))
            swd_send(c, swd_make_with_method(c, IS_BUBBLE, 0, NONE, 0), BEGIN, other);
        swd_flash(c, place_address(object), RING_LIGHT);
    } else {
        return 0;
    }
    swd_delete_anywhere(c, object);
    return -1;
}
PORT(8c0ac420) { c->r[0] = (uint32_t)ring(c, c->r[4], c->r[5], c->r[6]); }

static int32_t fire(kr_ctx *c, uint32_t vehicle) {
    const struct vehicle *v = VIEW(struct vehicle, vehicle);
    uint32_t first = make_ring(c, vehicle);
    struct shot *s = EDIT(struct shot, first);
    s->owner = vehicle;
    s->is.flags = FROM_WEAPON | FROM_SPECIAL | HAS_OWNER | STAYS | IS_TOLD | MOVES;
    s->is.number = v->is.number;
    s->is.kind = A_SHOT;
    s->is.place = *PLACE_IN(&s->is.at);
    s->is.strength = v->special_strength;
    s->is.full_strength = 50;
    s->is.method = IS_RING;
    swd_aim_straight(c, &s->is.at, v->target);
    swd_enter_lists(c, first);
    swd_set_timer(c, first, 16);
    s->flies = (vector){s->is.at.m[8] * 0.5f, s->is.at.m[9] * 0.5f, s->is.at.m[10] * 0.5f};
    swd_play(c, *VIEW(uint32_t, SOUNDS), SOUND_RING, 0, place_address(first));
    return 60;
}

/* ---- the vehicle ----------------------------------------------------------------------------------------------------------------- */

/* 0x8C0AC6A0 */
static int32_t landspeeder(kr_ctx *c, uint32_t vehicle, uint32_t message, uint32_t argument) {
    ENTER(0x8c0ac6a0u);
    FRAME(120);
    switch (message) {
    case MAKE: {
        uint32_t made = swd_make(c, vehicle, 0, sizeof(struct vehicle), WITH_MOVEMENT);
        return (int32_t)swd_make_on_four(c, made, MAKE_OF(LANDSPEEDER), 48, 128);
    }
    case BEGIN:
        swd_begin_vehicle(c, vehicle);
        swd_start_engine(c, vehicle);
        return 0;
    case TICK: {
        uint32_t wishes = swd_live(c, vehicle, argument);
        swd_drive_on_four(c, vehicle);
        if (argument) swd_engine_sounds(c, vehicle, wishes);
        else SPEND(13);
        return 0;
    }
    case SPECIAL:
        return fire(c, vehicle);
    case WOULD_HIT: {
        vector to = swd_target_from(c, argument);
        return swd_is_ahead(&to, 10.0f, 6);
    }
    }
    return swd_usual_answer(c, vehicle, message, argument);
}
PORT(8c0ac6a0) { c->r[0] = (uint32_t)landspeeder(c, c->r[4], c->r[5], c->r[6]); }
