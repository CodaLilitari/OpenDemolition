/* OpenDemolition's port: how the AT-ST and the Rancor walk. Their movement is what drives them: how far that goes on in a
 * tick depends on how fast they are.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "modules.h"
#include "sound.h"
#include "terrain.h"

#include <math.h>

void swd_change_steps(kr_ctx *c, uint32_t vehicle, uint32_t movement, uint32_t ticks, uint8_t what) {
    swd_go_over_to_at(c, vehicle, movement, (uint32_t)whole(LEGS(vehicle)->time), ticks);
    LEGS(vehicle)->what = what;
}

static void move_legs(kr_ctx *c, uint32_t vehicle, const struct way_to_walk *how) {
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    struct legs *l = LEGS(vehicle);
    float ahead = v->ahead > 0.0f ? v->ahead : 0.0f, moves = fabsf(v->spin.y) + ahead;
    switch (l->what) {
    case STANDS:
        l->step = 1.0f;
        if (moves > how->starts) swd_change_steps(c, vehicle, TURNING, 16, TURNS);
        break;
    case TURNS:
        if (!(0.0052083334885537624f > moves)) {
            l->still = 0;
        } else if (++l->still == 6) {
            swd_change_steps(c, vehicle, STANDING, 16, STANDS);
            break;
        }
        l->step = moves * how->turning;
        if (how->walks > 0.0f && !(how->walks > v->ahead)) swd_change_steps(c, vehicle, WALKING, 8, WALKS);
        break;
    case WALKS:
        l->step = how->walking * ahead;
        if (how->slows > (how->walks > 0.0f ? v->ahead : l->step)) swd_change_steps(c, vehicle, TURNING, 16, TURNS);
        break;
    case FIRES:
        v->throttle = -120;
        l->step = 1.0f;
        break;
    }
    l->time += l->step;
    swd_move_on(c, vehicle, l->time);
}

/* What is below it: how far its lower foot is in that, or, if both feet are in the air, its middle. A foot that comes down
 * can be heard. */
static float find_ground(kr_ctx *c, uint32_t vehicle, const struct way_to_walk *how, vector *normal, uint32_t *kind) {
    const struct vehicle *v = VIEW(struct vehicle, vehicle);
    struct legs *l = LEGS(vehicle);
    vector feet[2], normals[2];
    uint32_t kinds[2];
    float deep[2];
    for (int i = 0; i < 2; i++) feet[i] = *VIEW(vector, swd_place_in_world(c, l->feet[i]));
    for (int i = 0; i < 2; i++) deep[i] = feet[i].y - swd_height_under(c, vehicle, &feet[i], &normals[i], &kinds[i]) + how->over_foot;
    int second = deep[1] > deep[0];
    float deepest = deep[0] > deep[1] ? deep[0] : deep[1];
    *normal = normals[0];
    *kind = kinds[0];
    if (-0.03125f > deepest) {
        float ground = swd_height_under(c, vehicle, PLACE_IN(&v->is.at), normal, kind);
        return v->is.at.m[13] + v->hover - ground;
    }
    if (-0.03125f > deep[!second]) {                /* It stands on one foot. */
        if (second) {
            *normal = normals[1];
            *kind = kinds[1];
        }
        if (l->last != second + 1) {
            l->last = (uint8_t)(second + 1);
            uint32_t sounds = VIEW(struct kit, v->is.kit)->sounds;
            WITH_ROOM(place, sizeof(vector)) {
                *EDIT(vector, place) = feet[second];
                swd_play(c, sounds, how->one_foot ? 1 : (uint32_t)second, 0, place);
            }
        }
    }
    return deepest;
}

static int against(float normal, float speed) { return (0.0f > normal) != (0.0f > speed); }
static float back(float normal, float speed, float bounces) {
    return bounces > 0.0f ? -speed * bounces : normal * 0.015625f - speed;
}

void swd_walk(kr_ctx *c, uint32_t vehicle, const struct way_to_walk *how) {
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    float *at = &v->is.at.m[12];
    const float *ahead = &v->is.at.m[8];
    v->spin.x += ahead[1] * how->levels - v->spin.x * 0.125f;
    v->spin.z += -v->is.at.m[1] * how->levels - v->spin.z * 0.125f;
    v->spin.y += (v->steer * 0.25f - v->spin.y) * 0.125f;
    swd_turn_a_little(c, &v->is.at, v->spin.x, v->spin.y, v->spin.z);
    swd_straighten(c, &v->is.at);
    move_legs(c, vehicle, how);

    vector normal;
    uint32_t kind;
    float deep = find_ground(c, vehicle, how, &normal, &kind), gravity = *VIEW(float, GRAVITY);
    vector push = {0.0f, gravity, 0.0f};
    if (-0.03125f > deep) {
        if (how->one_foot) LEGS(vehicle)->last = 0;
        v->is.flags &= ~(uint32_t)(ON_SOMETHING | ON_GROUND);
    } else {
        int is_wall = normal.y > -0.75f && kind && !VIEW(struct ground, kind)->soft;
        int along_x = fabsf(normal.x) > fabsf(normal.z);
        if (is_wall && (along_x ? against(normal.x, v->speed.x) : against(normal.z, v->speed.z))) {
            push.y = -v->speed.y;
            if (along_x) push.x = back(normal.x, v->speed.x, how->bounces);
            else push.z = back(normal.z, v->speed.z, how->bounces);
        } else {
            at[1] -= deep;
            float engine = 0.0f > v->ahead ? 120.0f : (float)v->throttle;
            push.x = ahead[0] * engine * how->engine + normal.x * gravity;
            push.z = ahead[2] * engine * how->engine + normal.z * gravity;
            push.y = (normal.y + 1.0f) * gravity;
        }
        v->is.flags |= kind ? ON_SOMETHING | ON_GROUND : ON_SOMETHING;
    }
    swd_keep_ahead(v, (const vector *)(const void *)ahead, 0.125f, &push);
    swd_add_drag(v, &push);
    v->speed.x += push.x;
    v->speed.y += push.y;
    v->speed.z += push.z;
}

void swd_lean(kr_ctx *c, uint32_t vehicle) {
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    vector normal;
    swd_slope_at(c, &normal, v->is.at.m[12], v->is.at.m[14]);
    swd_unit_of(c, &normal, &normal);
    swd_turn_back(c, &v->is.at, &normal, &normal);
    v->spin.x += -normal.z * 0.015625f - v->spin.x * 0.125f;
    v->spin.z += normal.x * 0.015625f - v->spin.z * 0.125f;
    v->spin.y += -v->spin.y * 0.125f;
    swd_turn_a_little(c, &v->is.at, v->spin.x, v->spin.y, v->spin.z);
    swd_straighten(c, &v->is.at);
}
