/* OpenDemolition's port: curves through two points, with a direction and a speed at each. That is a cubic one. What moves
 * along it does so in steps of equal time, which takes three additions for each step.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "curves.h"

#include <math.h>
#include <stddef.h>

struct cubic { float a, b, c, d; };                 /* a*t*t*t + b*t*t + c*t + d */
struct on_curve { float at, slope; };
_Static_assert(sizeof(struct curve) == 56 && offsetof(struct curve_end, steps) == 18, "a curve");

/* 0x8C07AEE0: steppers for `count` such numbers. The whole way takes 1 / step steps. */
void swd_begin_steps(kr_ctx *c, const struct both *at, const struct both *speed, int32_t count, struct stepper *s, float step) {
    ENTER(0x8c07aee0u);
    float square = step * step, cube = step * square;
    for (int32_t i = 0; i < count; i++) {
        if (i) SPEND(41);
        float b = (((at[i].from * -3.0f + at[i].to * 3.0f) - (speed[i].from + speed[i].from)) - speed[i].to) * square;
        float a = ((((at[i].from + at[i].from) - (at[i].to + at[i].to)) + speed[i].from) + speed[i].to) * cube;
        s[i] = (struct stepper){at[i].from, speed[i].from * step + (a + b), (b + b) + a * 6.0f, a * 6.0f};
    }
}
PORT(8c07aee0) {
    int32_t count = (int32_t)c->r[6];
    if (count <= 0) {
        ENTER(0x8c07aee0u);
        return;
    }
    uint32_t bytes = 8u * (uint32_t)count;
    swd_begin_steps(c, kr_port_view(c->r[4], bytes), kr_port_view(c->r[5], bytes), count, kr_port_edit(c->r[7], 2u * bytes), kr_f(c, 4));
}

/* 0x8C07AFA0 */
void swd_step(kr_ctx *c, int32_t count, struct stepper *s) {
    ENTER(0x8c07afa0u);
    for (int32_t i = 0; i < count; i++) {
        if (i) SPEND(18);
        s[i].at += s[i].by;
        s[i].by += s[i].by_by;
        s[i].by_by += s[i].by_by_by;
    }
}
PORT(8c07afa0) {
    int32_t count = (int32_t)c->r[4];
    swd_step(c, count, count > 0 ? kr_port_edit(c->r[5], 16u * (uint32_t)count) : NULL);
}

/* 0x8C07AFE0: the curves themselves */
static void make_cubics(kr_ctx *c, const struct both *at, const struct both *speed, int32_t count, struct cubic *result) {
    ENTER(0x8c07afe0u);
    for (int32_t i = 0; i < count; i++) {
        if (i) SPEND(31);
        float a = (((at[i].from + at[i].from) - (at[i].to + at[i].to)) + speed[i].from) + speed[i].to;
        float b = ((-3.0f * at[i].from + at[i].to * 3.0f) - (speed[i].from + speed[i].from)) - speed[i].to;
        result[i] = (struct cubic){a, b, speed[i].from, at[i].from};
    }
}
PORT(8c07afe0) {
    int32_t count = (int32_t)c->r[6];
    if (count <= 0) {
        ENTER(0x8c07afe0u);
        return;
    }
    uint32_t bytes = 8u * (uint32_t)count;
    make_cubics(c, kr_port_view(c->r[4], bytes), kr_port_view(c->r[5], bytes), count, kr_port_edit(c->r[7], 2u * bytes));
}

/* 0x8C07B060: where they are at a time from 0 to 1, and how fast they change then */
static void look_at(kr_ctx *c, const struct cubic *curves, int32_t count, struct on_curve *result, float t) {
    ENTER(0x8c07b060u);
    float square = t * t, cube = square * t, three = 3.0f * square;
    for (int32_t i = 0; i < count; i++) {
        if (i) SPEND(26);
        const struct cubic *q = &curves[i];
        result[i] = (struct on_curve){(q->c * t + (q->a * cube + q->b * square)) + q->d, (three * q->a + (q->b + q->b) * t) + q->c};
    }
}
PORT(8c07b060) {
    int32_t count = (int32_t)c->r[5];
    if (count <= 0) {
        ENTER(0x8c07b060u);
        return;
    }
    look_at(c, kr_port_view(c->r[4], 16u * (uint32_t)count), count, kr_port_edit(c->r[6], 8u * (uint32_t)count), kr_f(c, 4));
}

/* 0x8C07B0E0 */
void swd_next_stretch(kr_ctx *c, uint32_t curve, struct stepper *s, int32_t *so_far, int32_t *count) {
    ENTER(0x8c07b0e0u);
    FRAME(160);
    const struct curve *v = VIEW(struct curve, curve);
    const struct curve_end *from = VIEW(struct curve_end, v->from), *to = VIEW(struct curve_end, v->to);
    int32_t steps = to->flags & HAS_STEPS ? to->steps : 120, left = steps - *so_far;
    struct both at[2] = {{from->place.x, to->place.x}, {from->place.z, to->place.z}};
    struct both speed[2] = {{v->leaves.x * 3.0f, v->arrives.x * -3.0f}, {v->leaves.z * 3.0f, v->arrives.z * -3.0f}};
    if (!*so_far && left <= 256) {
        *count = steps;
    } else {                                        /* A part of a curve is one, too. */
        if (left > 256) left = left / 2 < 256 ? left / 2 : 256;
        *count = left;
        struct cubic whole_way[2];
        struct on_curve here[2];
        float part = (float)left / (float)steps;
        int32_t end = left + *so_far;
        make_cubics(c, at, speed, 2, whole_way);
        if (*so_far) look_at(c, whole_way, 2, here, (float)*so_far / (float)steps);
        for (int i = 0; i < 2; i++) {
            if (*so_far) at[i].from = here[i].at;
            speed[i].from = (*so_far ? here[i].slope : speed[i].from) * part;
        }
        if (end < steps) look_at(c, whole_way, 2, here, (float)end / (float)steps);
        for (int i = 0; i < 2; i++) {
            if (end < steps) at[i].to = here[i].at;
            speed[i].to = (end < steps ? here[i].slope : speed[i].to) * part;
        }
        *so_far = end < steps ? end : 0;
    }
    swd_begin_steps(c, at, speed, 2, s, 1.0f / (float)*count);
}
PORT(8c07b0e0) {
    swd_next_stretch(c, c->r[4], kr_port_edit(c->r[5], 32u), EDIT(int32_t, c->r[6]), EDIT(int32_t, c->r[7]));
}

/* ---- routes ------------------------------------------------------------------------------------------------------------------ */

/* Another curve with the same number where this one ends: which one there, or how many there are. A step costs
 * `each`. */
static uint32_t goes_on(kr_ctx *c, uint32_t curve, uint32_t each) {
    const struct curve *v = VIEW(struct curve, curve);
    const struct curve_end *end = VIEW(struct curve_end, v->to);
    const uint32_t *there = kr_port_view(v->to + 32u, 4u * end->count);
    for (uint32_t i = 0; i < end->count; i++) {
        if (i) SPEND(each);
        if (there[i] != curve && VIEW(struct curve, there[i])->route == v->route) return i;
    }
    return end->count;
}
static uint32_t curve_at_end(uint32_t curve, uint32_t which) { return *VIEW(uint32_t, VIEW(struct curve, curve)->to + 32u + 4u * which); }
static int ends(uint32_t curve, uint32_t which) { return which >= VIEW(struct curve_end, VIEW(struct curve, curve)->to)->count; }

/* 0x8C0926C0, 0x8C092640 and 0x8C092580. A route that does not go round is a mistake in an arena: the game stops. */
uint32_t swd_next_curve(kr_ctx *c, uint32_t curve) {
    ENTER(0x8c0926c0u);
    uint32_t which = goes_on(c, curve, 12);
    if (!ends(curve, which)) return curve_at_end(curve, which);
    kr_trapa(c, 0u, 0x8C092702u);
    return 0;
}
uint32_t swd_curve_after(kr_ctx *c, uint32_t curve, int32_t count) {
    ENTER(0x8c092640u);
    while (count--) {
        SPEND(38);
        uint32_t which = goes_on(c, curve, 12);
        if (ends(curve, which)) {
            kr_trapa(c, 0u, 0x8C092698u);
            return 0;
        }
        curve = curve_at_end(curve, which);
    }
    return curve;
}
int32_t swd_go_round(kr_ctx *c, uint32_t curve, int32_t *steps) {
    ENTER(0x8c092580u);
    uint32_t now = curve;
    int32_t count = 0, all = 0;
    *steps = 0;
    if (!curve) return 0;
    for (;;) {
        const struct curve_end *end = VIEW(struct curve_end, VIEW(struct curve, now)->to);
        uint32_t which = goes_on(c, now, 12);
        if (ends(now, which)) {
            SPEND(47);
            kr_trapa(c, 0u, 0x8C0925A0u);
            return 0;
        }
        count++;
        all += end->flags & HAS_STEPS ? end->steps : 120;
        now = curve_at_end(now, which);
        if (now == curve) break;
        SPEND(46);
    }
    *steps = all;
    return count;
}
PORT(8c0926c0) { c->r[0] = swd_next_curve(c, c->r[4]); }
PORT(8c092640) { c->r[0] = swd_curve_after(c, c->r[4], (int32_t)c->r[5]); }
PORT(8c092580) { c->r[0] = (uint32_t)swd_go_round(c, c->r[4], EDIT(int32_t, c->r[5])); }

/* 0x8C092720 */
uint32_t swd_curve_of(kr_ctx *c, int32_t route) {
    ENTER(0x8c092720u);
    int32_t count = *VIEW(int32_t, END_COUNT);
    for (int32_t i = 0; i < count; i++) {
        if (i) SPEND(23);
        uint32_t end = *VIEW(uint32_t, *VIEW(uint32_t, ENDS) + 4u * (uint32_t)i);
        for (uint32_t k = 0, all = VIEW(struct curve_end, end)->count; k < all; k++) {
            if (k) SPEND(9);
            uint32_t curve = *VIEW(uint32_t, end + 32u + 4u * k);
            if (VIEW(struct curve, curve)->route == route) return curve;
        }
    }
    return 0;
}
PORT(8c092720) { c->r[0] = swd_curve_of(c, (int32_t)c->r[4]); }

/* 0x8C091780 */
void swd_make_curve(kr_ctx *c, uint32_t curve) {
    ENTER(0x8c091780u);
    struct curve *v = EDIT(struct curve, curve);
    const vector *from = &VIEW(struct curve_end, v->from)->place, *to = &VIEW(struct curve_end, v->to)->place;
    v->three.x = ((v->leaves.x - v->arrives.x) * 3.0f + ((from->x - to->x) + (from->x - to->x))) * 0.0625f;
    v->three.z = ((v->leaves.z - v->arrives.z) * 3.0f + ((from->z - to->z) + (from->z - to->z))) * 0.0625f;
    v->two.x = (v->arrives.x * 3.0f + ((to->x - from->x) * 3.0f - v->leaves.x * 6.0f)) * 0.0625f;
    v->two.z = (v->arrives.z * 3.0f + ((to->z - from->z) * 3.0f - v->leaves.z * 6.0f)) * 0.0625f;
    v->one.x = v->leaves.x * 0.1875f;
    v->one.z = v->leaves.z * 0.1875f;
}
PORT(8c091780) { swd_make_curve(c, c->r[4]); }

/* ---- on a route -------------------------------------------------------------------------------------------------------------- */

int swd_travel(kr_ctx *c, struct journey *j) {
    if (--j->left > 0) {
        swd_step(c, 2, &j->x);
        return 0;
    }
    int result = j->so_far ? NEXT_STRETCH : NEXT_CURVE;
    if (result == NEXT_CURVE) j->curve = swd_next_curve(c, j->curve);
    swd_next_stretch(c, j->curve, &j->x, &j->so_far, &j->left);
    return result;
}

uint32_t swd_nearest_curve(kr_ctx *c, uint32_t first, const vector *place, unsigned each) {
    uint32_t curve = first, nearest = 0;
    float least = 1000.0f;
    for (;;) {
        const vector *begins = &VIEW(struct curve_end, VIEW(struct curve, curve)->from)->place;
        float away = fabsf(begins->x - place->x) + fabsf(begins->z - place->z);
        if (least > away) {
            nearest = curve;
            least = away;
        }
        curve = swd_next_curve(c, curve);
        if (curve == first) return nearest;
        SPEND(each);
    }
}

uint32_t swd_curve_near(kr_ctx *c, uint32_t first, const vector *place, unsigned each) {
    for (uint32_t curve = first;;) {
        const vector *begins = &VIEW(struct curve_end, VIEW(struct curve, curve)->from)->place;
        if (1.5f > fabsf(begins->x - place->x) + fabsf(begins->z - place->z)) return curve;
        if (curve != first) SPEND(each);
        curve = swd_next_curve(c, curve);
        if (curve == first) return curve;
    }
}

/* 0x8C092060: how many whole cells a number is away from what lies between two others */
static int32_t cells_away(float at, float one, float other) {
    int32_t above = whole(at - (one > other ? one : other)), below = whole(at - (one > other ? other : one));
    return (above > 0 ? above : 0) + (below < 0 ? -below : 0);
}
uint32_t swd_curve_at(kr_ctx *c, const vector *place, int32_t route) {
    ENTER(0x8c092060u);
    int32_t least = INT32_MAX, count = *VIEW(int32_t, END_COUNT);
    uint32_t nearest = 0, ends = *VIEW(uint32_t, ENDS);
    for (int32_t i = 0; i < count; i++) {
        if (i) SPEND(108);
        uint32_t end = *VIEW(uint32_t, ends + 4u * (uint32_t)i);
        const struct curve_end *from = VIEW(struct curve_end, end);
        const uint32_t *curves = kr_port_view(end + 32u, 4u * from->count);
        for (uint32_t k = 0; k < from->count; k++) {
            if (k) SPEND(87);
            const struct curve *v = VIEW(struct curve, curves[k]);
            if (v->from != end || (route != -1 && v->route != route)) continue;
            const vector *to = &VIEW(struct curve_end, v->to)->place;
            int32_t away = cells_away(place->x, from->place.x, to->x) + cells_away(place->z, from->place.z, to->z);
            if (away >= least) continue;
            least = away;
            nearest = curves[k];
        }
    }
    return nearest;
}
PORT(8c092060) { c->r[0] = swd_curve_at(c, VIEW(vector, c->r[4]), (int32_t)c->r[5]); }
