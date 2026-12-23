/* OpenDemolition's port: a frozen vehicle. Something holds it for five seconds, in which it only falls. Then the ice breaks:
 * splinters fly, and whoever has frozen it has hit it.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "match.h"
#include "sound.h"
#include "terrain.h"
#include "vehicles.h"

#define SPLINTER 0x8C07A2A0u                        /* methods */
#define ICE      0x8C07A3A0u

struct splinter {
    struct object is;
    vector turns;                                   /* in a tick */
    uint32_t unknown;
    vector flies;
    int32_t left;                                   /* ticks */
    uint32_t unknown_too[2];
};
struct ice {
    struct object is;                               /* its strength is what the hit takes from a shield, full_strength what goes through */
};
#define HELD(ice) VIEW(struct object, ice)->others[0]
#define FROZEN_BY(ice) VIEW(struct object, ice)->others[1]
_Static_assert(sizeof(struct splinter) == 208, "a splinter");

/* 0x8C07A2A0 */
static int32_t splinter(kr_ctx *c, uint32_t object, uint32_t message) {
    ENTER(0x8c07a2a0u);
    FRAME(24);
    if (message != TICK) return 0;
    struct splinter *s = EDIT(struct splinter, object);
    float *at = &s->is.at.m[12];
    at[0] += s->flies.x;
    at[1] += s->flies.y;
    at[2] += s->flies.z;
    s->flies.y += 0.0008544921875f;
    s->is.angles.x += s->turns.x;
    s->is.angles.y += s->turns.y;
    s->is.angles.z += s->turns.z;
    swd_turn_in_place(c, object);
    float ground = swd_height_at(c, at[0], at[2]);
    if (at[1] > ground) {
        s->flies.y = -s->flies.y * 0.5f;
        at[1] = ground;
    }
    if (--s->left) return 0;
    swd_delete_second(c, object);
    return -2;
}
PORT(8c07a2a0) { c->r[0] = (uint32_t)splinter(c, c->r[4], c->r[5]); }

static void break_up(kr_ctx *c, uint32_t vehicle) {
    const struct object *v = VIEW(struct object, vehicle);
    int32_t count = whole(v->radius * 16.0f);
    for (int32_t i = 0; i < count; i++) {
        if (i) SPEND(90);
        uint32_t object = swd_make(c, *VIEW(uint32_t, KITS), i & 1 ? 136 : 135, sizeof(struct splinter), WITH_MOVEMENT);
        struct splinter *s = EDIT(struct splinter, object);
        for (int k = 12; k < 15; k++) s->is.at.m[k] = v->at.m[k];
        s->is.method = SPLINTER;
        float *flies = &s->flies.x, *turns = &s->turns.x;
        for (int k = 0; k < 3; k++) flies[k] = (float)swd_random(c) * 4.263305072527146e-06f - 0.06984999030828476f;
        for (int k = 0; k < 3; k++) turns[k] = (float)(swd_random(c) & 31);
        s->left = 60;
        swd_enter_second(c, object);
        swd_is_told_now(c, object);
    }
}

/* 0x8C07A3A0: what holds it. `argument` is the vehicle, when it begins. */
static int32_t ice(kr_ctx *c, uint32_t object, uint32_t message, uint32_t argument) {
    ENTER(0x8c07a3a0u);
    FRAME(64);
    struct object *o = EDIT(struct object, object);
    if (message == TICK) {
        swd_fall(c, HELD(object));
        return 0;
    }
    if (message == BEGIN) {
        struct object *v = EDIT(struct object, argument);
        v->flags |= FROZEN;
        o->others[0] = argument;
        swd_is_not_told(c, argument);
        if (v->number < 0) swd_rumble_softly(c, ~v->number, 255, 6, 128);
        return 0;
    }
    if (message != TIME_IS_UP) return 0;
    uint32_t vehicle = HELD(object);
    if (!(o->flags & IS_TOLD)) {                    /* It has only been hit so far. */
        swd_is_told_now(c, object);
        swd_set_timer(c, object, 300);
        swd_end_power(c, vehicle);
        swd_change_models(c, vehicle, 128, 0, 12);
        return 0;
    }
    swd_change_models(c, vehicle, 0, 128, 0);
    break_up(c, vehicle);
    swd_play(c, *VIEW(uint32_t, SOUNDS), 11, 0, vehicle + (uint32_t)offsetof(struct object, at) + 48u);
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    v->is.at.m[13] -= v->hover;
    swd_is_told_now(c, vehicle);
    v->is.flags &= ~(uint32_t)FROZEN;
    uint32_t from = o->flags & HAS_OWNER ? FROZEN_BY(object) : 0;
    uint32_t how = (o->flags >> 30 & 1u) | (o->flags >> 31 << 1);
    swd_hit_by(c, vehicle, from, (uint16_t)o->strength, (uint16_t)o->full_strength, how, VIEW(vector, NOWHERE));
    swd_delete(c, object);
    if (v->is.number < 0) swd_rumble(c, ~v->is.number, 8, 255, 2, 32);
    return -1;
}
PORT(8c07a3a0) { c->r[0] = (uint32_t)ice(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C07A6C0: freezes one, if it can be hurt. Returns what holds it, or 0. */
uint32_t swd_freeze(kr_ctx *c, uint32_t vehicle, uint32_t strength) {
    ENTER(0x8c07a6c0u);
    FRAME(16);
    if (VIEW(struct vehicle, vehicle)->state & NEVER_HURT) return 0;
    uint32_t object = swd_make_with_method(c, ICE, 0, NONE, 0);
    EDIT(struct object, object)->strength = (int16_t)strength;
    swd_send(c, object, BEGIN, vehicle);
    return object;
}
PORT(8c07a6c0) { c->r[0] = swd_freeze(c, c->r[4], c->r[5]); }
