/* OpenDemolition's port: how those vehicles drive that go neither on four feet nor on two (driving.c). The game has a copy
 * of this in every one of their modules, with other numbers in it.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "modules.h"
#include "terrain.h"

#include <math.h>

static int is_wall(const vector *normal, uint32_t kind, float steep) {
    return normal->y > steep && kind && !VIEW(struct ground, kind)->soft;
}
static void is_on(struct vehicle *v, uint32_t kind) { v->is.flags |= kind ? ON_SOMETHING | ON_GROUND : ON_SOMETHING; }

/* Its engine pushes it ahead, it does not go sideways for long, and the faster it is the more holds it back. Then it goes
 * on for a tick. `along` is where it goes. */
static void go(kr_ctx *c, uint32_t vehicle, vector push, const vector *along) {
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    const float *ahead = &v->is.at.m[8];
    float throttle = (float)v->throttle;
    if (0.0f > throttle && 0.0f > v->ahead) throttle = -throttle;       /* That only stops it: it never drives backwards. */
    push.x += ahead[0] * throttle * (1.0f / 24576.0f);
    push.z += throttle * ahead[2] * (1.0f / 24576.0f);
    swd_keep_ahead(v, along, 0.0625f, &push);
    swd_add_drag(v, &push);
    v->speed.x += push.x;
    v->speed.y += push.y;
    v->speed.z += push.z;
    swd_drift(c, vehicle);
}
static vector where_it_faces(const struct vehicle *v) { return (vector){v->is.at.m[8], v->is.at.m[9], v->is.at.m[10]}; }

/* ---- gliding --------------------------------------------------------------------------------------------------------------------------- */

/* Pushes a corner out of the ground, or away from a wall. In a wall counts from a cell's height below it on. */
static void push_corner(kr_ctx *c, uint32_t vehicle, vector corner, const struct way_to_glide *how) {
    const matrix *from = &VIEW(struct object, vehicle)->at;
    vector at, normal, push = {0.0f, 0.0f, 0.0f};
    uint32_t kind;
    swd_place(c, from, &corner, &at);
    float deep = at.y - swd_height_under(c, vehicle, &at, &normal, &kind);
    if (!(deep > -1.0f)) return;
    if (is_wall(&normal, kind, how->steep)) {
        if (fabsf(normal.x) > fabsf(normal.z)) push.x = normal.x * 0.015625f;
        else push.z = normal.z * 0.015625f;
    } else if (deep > 0.0f) {
        push.y = -deep * 0.0078125f;
    } else {
        return;
    }
    if (how->halfway) {
        corner = (vector){corner.x * 0.5f, corner.y * 0.5f, corner.z * 0.5f};
        swd_place(c, from, &corner, &at);
    }
    swd_push_in_world(c, vehicle, &push, &at);
}

/* How far the edge that is ahead is above where it shall be; below 0 it is too low. */
static float height_ahead(kr_ctx *c, uint32_t vehicle, const struct box *box, const struct way_to_glide *how, uint32_t *kind) {
    const struct vehicle *v = VIEW(struct vehicle, vehicle);
    vector edge = {0.0f, box->high.y, v->ahead > 0.0f ? box->high.z : box->low.z};
    swd_place(c, &v->is.at, &edge, &edge);
    if (how->from_middle) edge.y = v->is.at.m[13] - 0.625f;
    float ground = swd_height_under(c, vehicle, &edge, NULL, kind), liquid = *VIEW(float, LIQUID);
    if (how->from_middle == 2) edge.y += 0.625f;
    if (liquid != 0.0f && *VIEW(float, LIQUID_END) > edge.z && ground > liquid) ground = liquid;
    return ground - (edge.y + how->hover);
}

void swd_glide(kr_ctx *c, uint32_t vehicle, const struct way_to_glide *how) {
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    const struct box *box = &VIEW(struct bounds, v->is.bounds)->is.box;
    for (int i = 0; i < 8; i++) {
        if (i) SPEND(how->cycles);
        push_corner(c, vehicle, (vector){i & 1 ? box->high.x : box->low.x, i & 4 ? box->high.y : box->low.y,
                                         i & 2 ? box->high.z : box->low.z}, how);
    }

    vector push = {0.0f, 0.0f, 0.0f};
    uint32_t kind;
    float above = height_ahead(c, vehicle, box, how, &kind);
    if (above > 0.0f) {
        float falls = 0.0078125f * above, most = *VIEW(float, GRAVITY);
        push.y += most > falls ? falls : most;
        if (!(1.875f > above)) above = 1.875f;
        if (how->softly) above *= 0.5f;
    } else if (above > -0.46875f) {
        push.y += 0.0078125f * above - v->speed.y * how->slows;
    } else {
        push.y += how->lifts * above - v->speed.y * 0.125f;
    }
    v->spin.x += (0.0f > v->ahead ? above : -above) * how->nose;
    is_on(v, kind);

    vector along = where_it_faces(v);
    if (how->level) {
        along.y = 0.0f;
        swd_unit_of(c, &along, &along);
    }
    go(c, vehicle, push, &along);

    float turns = v->steer * v->turns;
    v->spin.x += fabsf(turns) * how->leans + (v->is.at.m[9] * 0.00390625f - v->spin.x * 0.0625f);
    v->spin.y += turns * 0.0625f - 0.125f * v->spin.y;
    v->spin.z += turns * how->leans + (-v->is.at.m[1] * 0.00390625f - v->spin.z * 0.0625f);
}

/* ---- on a strut ------------------------------------------------------------------------------------------------------------------------ */

/* It ends at a mark of the vehicle. */
void swd_make_strut(kr_ctx *c, uint32_t vehicle, int16_t damping) {
    uint32_t mark = swd_mark_on(c, vehicle, 0x8000u);
    if (!mark) return;
    vector at = VIEW(struct piece, mark)->place;
    *EDIT(struct strut, BEHIND(vehicle)) = (struct strut){at, -0.3125f, at.y, 92, damping};
}

/* What stops it against a wall, along one axis of the map */
static float stopping(float normal, float speed) {
    return (0.0f > normal) != (0.0f > speed) ? normal * 0.015625f - speed : 0.0f;
}
/* The end of the strut in a wall goes to the near side of the cell. */
static float near_side(kr_ctx *c, float at, float normal) {
    float cell = swd_floor(c, at);
    return normal > 0.0f ? cell + 1.0f : cell;
}

int swd_hop(kr_ctx *c, uint32_t vehicle, const struct way_to_hop *how) {
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    if (!(v->is.at.m[5] > 0.00390625f)) {
        swd_tumble(c, vehicle);
        v->spin.x += v->is.at.m[9] * how->levels - v->spin.x * 0.0625f;
        v->spin.z += -v->is.at.m[1] * 0.0078125f - v->spin.z * 0.0625f;
        return 0;
    }
    struct strut *s = EDIT(struct strut, BEHIND(vehicle));
    vector push = {0.0f, 0.0f, 0.0f}, at, normal, seen;     /* the ground below its end, in the world and seen from the vehicle */
    uint32_t kind;
    swd_place(c, &v->is.at, &s->at, &at);
    at.y = swd_height_under(c, vehicle, &at, &normal, &kind);
    float liquid = *VIEW(float, LIQUID);
    if (liquid != 0.0f && *VIEW(float, LIQUID_END) > at.z && at.y > liquid) {
        at.y = liquid;
        normal = (vector){0.0f, -1.0f, 0.0f};
    }
    swd_place_back(c, &v->is.at, &at, &seen);
    if (s->lowest > seen.y) {
        if (is_wall(&normal, kind, -0.75f)) {
            if (fabsf(normal.x) > fabsf(normal.z)) {
                push.x = stopping(normal.x, v->speed.x);
                at.x = near_side(c, at.x, normal.x);
            } else {
                push.z = stopping(normal.z, v->speed.z);
                at.z = near_side(c, at.z, normal.z);
            }
            at.y = swd_height_under(c, vehicle, &at, NULL, NULL);
            swd_place_back(c, &v->is.at, &at, &seen);
        }
        if (s->lowest > seen.y) {
            float end = seen.y > s->highest ? seen.y : s->highest;
            push.y = (end - s->lowest) * (1.0f / 4096.0f) * (float)s->spring +
                     (seen.y - s->at.y) * (1.0f / 4096.0f) * (float)s->damping;
            s->at.y = seen.y;
            is_on(v, kind);
        }
    } else {
        s->at.y = s->lowest;
        if (how->lets_go) v->is.flags &= ~(uint32_t)(ON_SOMETHING | ON_GROUND);
    }
    push.y += *VIEW(float, GRAVITY);
    vector along = where_it_faces(v);
    go(c, vehicle, push, &along);

    float turns = v->steer * v->turns;
    v->spin.x += -v->ahead * how->bows + v->is.at.m[9] * how->levels - v->spin.x * 0.0625f;
    v->spin.y += turns * 0.0625f - 0.125f * v->spin.y;
    v->spin.z += turns * 0.015625f - v->is.at.m[1] * 0.0078125f - v->spin.z * 0.0625f;
    return 1;
}
