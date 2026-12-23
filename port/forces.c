/* OpenDemolition's port: what pushes and turns a vehicle, or something else that flies or falls freely.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "vehicles.h"

#include <math.h>

#define TOO_FAST 20.0f                              /* cells a tick */
#define FASTEST_SPIN 0.0625f


/* What the original does if something has gone wrong: it calls the debugger, which nobody has. */
static void look_at_speed(kr_ctx *c, float x, uint32_t at) {
    if (fabsf(x) > TOO_FAST) kr_trapa(c, 0u, at);
}

/* 0x8C071580: the spin as a matrix, which takes a point of the vehicle to how that moves, with the vehicle's own speed */
void swd_motion(kr_ctx *c, uint32_t vehicle, matrix *result) {
    ENTER(0x8c071580u);
    FRAME(16);
    const struct vehicle *v = VIEW(struct vehicle, vehicle);
    ENTER(0x8c0cd3d4u);                             /* It is cleared byte by byte. */
    for (int i = 1; i < 64; i++) SPEND(5);
    *result = (matrix){{0.0f, v->spin.z, -v->spin.y, 0.0f, -v->spin.z, 0.0f, v->spin.x, 0.0f, v->spin.y, -v->spin.x}};
    swd_turn_both(c, &v->is.at, result, result);
    memcpy(&result->m[12], &v->speed, sizeof v->speed);
}
PORT(8c071580) { swd_motion(c, c->r[4], EDIT(matrix, c->r[5])); }

static void go(kr_ctx *c, struct vehicle *v) {
    v->is.at.m[12] += v->speed.x;
    v->is.at.m[13] += v->speed.y;
    v->is.at.m[14] += v->speed.z;
    swd_straighten(c, &v->is.at);
}

/* 0x8C0716A0: moves something by its speed and its spin for one tick */
void swd_drift(kr_ctx *c, uint32_t object) {
    ENTER(0x8c0716a0u);
    FRAME(12);
    struct vehicle *v = EDIT(struct vehicle, object);
    swd_turn_a_little(c, &v->is.at, v->spin.x, v->spin.y, v->spin.z);
    look_at_speed(c, v->speed.x, 0x8C0716D2u);
    go(c, v);
}
PORT(8c0716a0) { swd_drift(c, c->r[4]); }

/* 0x8C071720 */
void swd_push_and_go(kr_ctx *c, uint32_t vehicle, const vector *push, const vector *turn) {
    ENTER(0x8c071720u);
    FRAME(12);
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    look_at_speed(c, push->x, 0x8C071736u);
    v->speed.x += push->x;
    v->speed.y += push->y;
    v->speed.z += push->z;
    v->spin.x = within(turn->x * v->light.x + v->spin.x, FASTEST_SPIN);
    v->spin.y = within(turn->y * v->light.y + v->spin.y, FASTEST_SPIN);
    v->spin.z = within(turn->z * v->light.z + v->spin.z, FASTEST_SPIN);
    swd_turn_a_little(c, &v->is.at, v->spin.x, v->spin.y, v->spin.z);
    go(c, v);
}
PORT(8c071720) { swd_push_and_go(c, c->r[4], VIEW(vector, c->r[5]), VIEW(vector, c->r[6])); }

/* 0x8C071860 */
void swd_push(kr_ctx *c, uint32_t vehicle, const vector *push, const vector *place) {
    ENTER(0x8c071860u);
    FRAME(36);
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    vector in_world;
    swd_turn(c, &v->is.at, push, &in_world);
    v->speed.x += in_world.x;
    v->speed.y += in_world.y;
    v->speed.z += in_world.z;
    look_at_speed(c, in_world.x, 0x8C0718ACu);
    v->spin.x += (place->y * push->z - push->y * place->z) * v->light.x * 128.0f;
    v->spin.y += (place->z * push->x - push->z * place->x) * v->light.y * 128.0f;
    v->spin.z += (place->x * push->y - place->y * push->x) * v->light.z * 128.0f;
}
PORT(8c071860) { swd_push(c, c->r[4], VIEW(vector, c->r[5]), VIEW(vector, c->r[6])); }

/* 0x8C071940 */
void swd_push_in_world(kr_ctx *c, uint32_t vehicle, const vector *push, const vector *place) {
    ENTER(0x8c071940u);
    FRAME(32);
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    const float *middle = &v->is.at.m[12];
    vector lever = {place->x - middle[0], place->y - middle[1], place->z - middle[2]};
    v->speed.x += push->x;
    v->speed.y += push->y;
    v->speed.z += push->z;
    look_at_speed(c, push->x, 0x8C07199Au);
    vector turn = {(lever.y * push->z - lever.z * push->y) * 16.0f, (lever.z * push->x - push->z * lever.x) * 16.0f,
                   (lever.x * push->y - lever.y * push->x) * 16.0f};
    swd_turn_back(c, &v->is.at, &turn, &turn);
    v->spin.x += turn.x * v->light.x * 8.0f;
    v->spin.y += turn.y * v->light.y * 8.0f;
    v->spin.z += turn.z * v->light.z * 8.0f;
}
PORT(8c071940) { swd_push_in_world(c, c->r[4], VIEW(vector, c->r[5]), VIEW(vector, c->r[6])); }

/* 0x8C071CE0: away from what it touches, if it still moves towards that */
void swd_bounce_off(kr_ctx *c, uint32_t vehicle, uint32_t touch) {
    ENTER(0x8c071ce0u);
    FRAME(28);
    if (!touch) return;
    const struct vehicle *v = VIEW(struct vehicle, vehicle);
    const struct touch *t = VIEW(struct touch, touch);
    float away = (v->speed.z * t->normal.z + (v->speed.x * t->normal.x + v->speed.y * t->normal.y)) * 0.125f;
    if (!(0.0f > away)) return;
    vector push;
    swd_turn_back(c, &v->is.at, &t->normal, &push);
    float much = -t->away * 0.0078125f - (away + away);
    push.x *= much;
    push.y *= much;
    push.z *= much;
    swd_push(c, vehicle, &push, &t->place);
}
PORT(8c071ce0) { swd_bounce_off(c, c->r[4], c->r[5]); }
