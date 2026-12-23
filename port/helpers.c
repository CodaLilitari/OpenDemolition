/* OpenDemolition's port: the helpers that a vehicle can pick up: one repairs it, one flies along and fires, and one gives
 * it energy.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "match.h"
#include "shots.h"
#include "vehicles.h"

#include <math.h>

/* The first and the last hang on their vehicle. `others[0]` is that. */
static void hangs_on(kr_ctx *c, uint32_t helper, uint32_t message, uint32_t argument) {
    if (message == TAKEN) {
        EDIT(struct object, helper)->others[0] = argument;
        swd_is_told_now(c, helper);
    } else if (message == DROPPED) {
        swd_take_off(c, helper);
        swd_is_not_told(c, helper);
    }
}

/* 0x8C08A740 */
static int32_t repairs(kr_ctx *c, uint32_t helper, uint32_t message, uint32_t argument) {
    ENTER(0x8c08a740u);
    FRAME(8);
    if (message != TICK) {
        hangs_on(c, helper, message, argument);
    } else if (*VIEW(uint32_t, FRAMES) % 16 == 0) {
        struct vehicle *v = EDIT(struct vehicle, VIEW(struct object, helper)->others[0]);
        if (!(v->state & WILL_BURST) && (uint16_t)v->is.strength < (uint16_t)v->is.full_strength) v->is.strength++;
    }
    return 0;
}
PORT(8c08a740) { c->r[0] = (uint32_t)repairs(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C08AB00 */
static int32_t charges(kr_ctx *c, uint32_t helper, uint32_t message, uint32_t argument) {
    ENTER(0x8c08ab00u);
    FRAME(8);
    if (message != TICK) {
        hangs_on(c, helper, message, argument);
    } else if (*VIEW(uint32_t, FRAMES) % 16 == 0) {
        struct vehicle *v = EDIT(struct vehicle, VIEW(struct object, helper)->others[0]);
        if (v->energy <= 511) v->energy++;
        if (v->shield <= 511) v->shield++;
    }
    return 0;
}
PORT(8c08ab00) { c->r[0] = (uint32_t)charges(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C08A820: this one is an object by itself. `place` is where it flies, seen from its vehicle. */
struct gunner {
    struct object is;
    vector speed;
    uint32_t target;
    uint32_t waits;                                 /* ticks until its next shot */
};
_Static_assert(sizeof(struct gunner) == 188, "a helper with a gun");

static void nears(float *speed, float to, float at) { *speed = ((to - at) * 0.00390625f - *speed * 0.0625f) + *speed; }

static void fly_along(kr_ctx *c, uint32_t helper, struct gunner *g, uint32_t turns) {
    uint32_t vehicle = g->is.others[0];
    vector *at = swd_at(helper), to;
    swd_place(c, &VIEW(struct object, vehicle)->at, &g->is.place, &to);
    to.y -= 0.5f;
    nears(&g->speed.x, to.x, at->x);
    nears(&g->speed.y, to.y, at->y);
    nears(&g->speed.z, to.z, at->z);
    at->x += g->speed.x;
    at->y += g->speed.y;
    at->z += g->speed.z;
    if ((g->is.phase - *VIEW(uint32_t, FRAMES)) % 64u == 0) g->target = swd_nearest_enemy(c, at, VIEW(struct object, vehicle)->number);
    if (!g->target) return;
    const vector *there = PLACE_IN(&VIEW(struct object, g->target)->at);
    float x = there->x - at->x, z = there->z - at->z;
    g->is.angles.y = (float)swd_angle(c, x, z);
    if (turns) swd_turn_in_place(c, helper);
    if (g->waits--) return;
    if (16.0f > fabsf(x) && 16.0f > fabsf(z)) {
        swd_fire_gun(c, vehicle, helper, g->target, 0);
        g->waits = (uint32_t)(swd_random(c) * 45 / 32768);
    } else {
        g->waits = 10;
    }
}

static uint32_t gunner(kr_ctx *c, uint32_t helper, uint32_t message, uint32_t argument) {
    ENTER(0x8c08a820u);
    FRAME(64);
    struct gunner *g = EDIT(struct gunner, helper);
    switch (message) {
    case TICK:
        fly_along(c, helper, g, argument);
        return 0;
    case TAKEN:
        g->is.place = *PLACE_IN(&g->is.at);
        g->is.others[0] = argument;
        swd_is_told_now(c, helper);
        swd_let_go(c, helper);
        g->speed = (vector){0.0f, 0.0f, 0.0f};
        swd_enter_lists(c, helper);
        return 0;
    case DROPPED:
        swd_remove(c, ALL, helper);
        swd_is_not_told(c, helper);
        return 0;
    case HOW_LARGE:
        return sizeof(struct gunner);
    }
    return 0;
}
PORT(8c08a820) { c->r[0] = gunner(c, c->r[4], c->r[5], c->r[6]); }
