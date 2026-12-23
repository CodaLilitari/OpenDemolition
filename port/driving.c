/* OpenDemolition's port: how vehicles drive.
 *
 * A vehicle floats: it pushes itself off the ground at four points, or at two if it is a walker, like a
 * spring that is damped. Its driver only wants something of it: to go forward or back, and to turn. The rest
 * comes from its speed, its spin, gravity and the slope of the ground. `y` points down, so an upright vehicle's
 * second axis does too.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "loading.h"
#include "sound.h"
#include "terrain.h"
#include "match.h"
#include "vehicles.h"
#include "weapons.h"

#include <math.h>
#include <stdlib.h>

#define MOST_STEERING (1.0f / 6.0f)
#define A_LITTLE 0.00390625f

static int16_t ground_at(kr_ctx *c, float x, float z) { return VIEW(struct ground, swd_ground_of_cell_at(c, x, z))->what; }

/* ---- what the driver wants --------------------------------------------------------------------------------------------- */

enum { FORWARD = 0x100, STOP = 0x200, LEFT = 0x400, RIGHT = 0x800 };             /* of a pad's `held` */

/* 0x8C083740: from a player's controller. Returns 1 if the vehicle shall go forward, and 2 more if that is
 * new, which starts it if it has stalled. */
uint32_t swd_take_wishes(kr_ctx *c, uint32_t vehicle, uint32_t pad) {
    ENTER(0x8c083740u);
    FRAME(12);
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    const struct pad *p = VIEW(struct pad, pad);
    float steer = v->steer;
    if (p->held & (LEFT | RIGHT)) {                 /* further to that side, and faster if it still steers to the other */
        if (p->held & LEFT) {
            float more = steer - ((0.0f > steer ? steer : 0.0f) * 0.015625f + A_LITTLE);
            steer = more > -MOST_STEERING ? more : -MOST_STEERING;
        } else {
            float more = A_LITTLE - (steer > 0.0f ? steer : 0.0f) * 0.015625f + steer;
            steer = MOST_STEERING > more ? more : MOST_STEERING;
        }
    } else if (abs(p->x) > 15) {
        float wish = *VIEW(float, STEERING_BY_STICK + 4u * (uint32_t)(p->x + 128));
        if (0.0f > wish * steer) steer = 0.0f > steer ? A_LITTLE : -A_LITTLE;
        else steer += within(wish - steer, A_LITTLE);
    } else {
        steer = 0.0f;
    }
    v->steer = steer;
    uint32_t result = p->y > 64 || p->held & FORWARD ? 1u : 0u;
    if (p->held & PRESSED(FORWARD) || (p->y > 64 && (uint8_t)p->stick_y >= 64)) result |= 2u;
    if (p->held & FORWARD) v->throttle = v->top;
    else if (p->held & STOP) v->throttle = (int16_t)-v->top;
    else v->throttle = (int16_t)(p->y * v->top / 128);
    return result;
}
PORT(8c083740) { c->r[0] = swd_take_wishes(c, c->r[4], c->r[5]); }

/* ---- making one ----------------------------------------------------------------------------------------------------------- */

/* 0x8C083440 */
void swd_set_strength(kr_ctx *c, uint32_t object, uint32_t strength) {
    ENTER(0x8c083440u);
    struct object *o = EDIT(struct object, object);
    o->strength = o->full_strength = (int16_t)strength;
}
PORT(8c083440) { swd_set_strength(c, c->r[4], c->r[5]); }

/* 0x8C083460: fills in what its make says */
uint32_t swd_set_make(kr_ctx *c, uint32_t vehicle, uint32_t make) {
    ENTER(0x8c083460u);
    FRAME(12);
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    const struct make *m = VIEW(struct make, make);
    v->is.number = 0;
    v->is.kind = A_VEHICLE;
    v->is.strength = v->is.full_strength = m->strength;
    v->pitch = 1.0f;
    v->drag = (float)m->drag * (1.0f / 65536.0f);
    if (VIEW(struct kit, v->is.kit)->movements) v->is.flags |= MOVES;
    v->hover = -v->is.place.y;
    v->light.x = m->light.x * (1.0f / 4096.0f);
    v->light.y = m->light.y * (1.0f / 4096.0f);
    v->light.z = m->light.z * (1.0f / 4096.0f);
    v->mass = m->mass;
    v->top = m->top;
    v->follow = m->follow;
    v->turns = m->turns;
    v->special_strength = m->special_strength;
    v->special_rest = m->special_rest;
    v->is.picture = swd_picture_of(c, vehicle);
    return vehicle;
}
PORT(8c083460) { c->r[0] = swd_set_make(c, c->r[4], c->r[5]); }

/* Its feet are pieces of its kit with the numbers 0x8000 and up. They are as far down as its bounds reach. */
static void set_feet(kr_ctx *c, uint32_t vehicle, unsigned count, float further, int16_t spring, int16_t damping, unsigned cycles) {
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    float low = *VIEW(float, v->is.bounds + 0x14u);
    for (unsigned i = 0; i < count; i++) {
        if (i) SPEND(cycles);
        uint32_t piece = swd_piece_numbered(c, v->is.kit, 0, 0x8000u + i);
        if (!piece) continue;
        const struct piece *p = VIEW(struct piece, piece);
        struct foot *f = &v->feet[i];
        f->at = (vector){p->place.x, low, p->place.z};
        f->gap = p->place.y - low;
        f->reach = f->gap + further;
        f->spring = spring;
        f->damping = damping;
    }
}
/* 0x8C083CC0: a vehicle with four, and 0x8C0843E0, a walker */
uint32_t swd_make_on_four(kr_ctx *c, uint32_t vehicle, uint32_t make, int16_t spring, int16_t damping) {
    ENTER(0x8c083cc0u);
    FRAME(36);
    swd_set_make(c, vehicle, make);
    set_feet(c, vehicle, 4, 0.3125f, spring, damping, 46);
    return vehicle;
}
uint32_t swd_make_on_two(kr_ctx *c, uint32_t vehicle, uint32_t make) {
    ENTER(0x8c0843e0u);
    FRAME(28);
    swd_set_make(c, vehicle, make);
    set_feet(c, vehicle, 2, 0.0f, 48, 128, 45);
    *EDIT(float, WALKER_LEAN(vehicle)) = 0.015625f;
    return vehicle;
}
PORT(8c083cc0) { c->r[0] = swd_make_on_four(c, c->r[4], c->r[5], (int16_t)c->r[6], (int16_t)c->r[7]); }
PORT(8c0843e0) { c->r[0] = swd_make_on_two(c, c->r[4], c->r[5]); }

/* 0x8C07E340: begins one. It is as high above the ground as it hovers, and has its gun. */
void swd_begin_vehicle(kr_ctx *c, uint32_t vehicle) {
    ENTER(0x8c07e340u);
    FRAME(24);
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    v->is.flags = (v->is.flags & 0xFFFFu) | 0x10000u | CAN_BE_SEEN | LIT_BY_GROUND | IS_TOLD | HAS_SHADOW;
    v->is.at.m[13] = v->is.place.y -= v->hover;
    v->target = *VIEW(uint32_t, PLAYERS);
    v->shield = v->energy = 512;
    uint32_t piece = IN_FRAME(0), on = swd_place_for_weapon(c, vehicle, THE_GUN, piece);
    v->gun = swd_make_weapon(c, THE_GUN);
    swd_hang_on_piece(c, on, *VIEW(uint32_t, piece), v->gun);
    swd_send(c, v->gun, TAKEN, vehicle);
}
PORT(8c07e340) { swd_begin_vehicle(c, c->r[4]); }

/* 0x8C07E3E0: the method of a vehicle. Most have a module of their own, which is a file. */
static uint32_t method_of(kr_ctx *c, uint32_t which) {
    ENTER(0x8c07e3e0u);
    FRAME(4);
    uint32_t method = swd_method_named(c, OF_VEHICLES, swd_contestant(which)->module);
    return method ? method : A_USUAL_VEHICLE;
}
PORT(8c07e3e0) { c->r[0] = method_of(c, c->r[4] & 0xFFFFu); }

/* 0x8C07E420: makes one where an example says. A player's comes from a kit of that player, if there is one. */
uint32_t swd_make_vehicle_at(kr_ctx *c, uint32_t example, int32_t which, int32_t number) {
    ENTER(0x8c07e420u);
    FRAME(16);
    if (which < 0 || !example) return 0;
    struct object *e = EDIT(struct object, example);
    e->method = method_of(c, (uint16_t)which);
    uint32_t own = number < 0 ? *VIEW(uint32_t, KITS + 4u * (uint32_t)(14 - number)) : 0;
    e->kit = own && VIEW(struct kit, own)->pieces ? own : *VIEW(uint32_t, KITS + 4u * (uint32_t)(which + 1));
    e->piece = 0;
    uint32_t vehicle = swd_make_like(c, example);
    EDIT(struct object, vehicle)->number = (int16_t)number;
    EDIT(struct vehicle, vehicle)->which = (uint8_t)which;
    return vehicle;
}
PORT(8c07e420) { c->r[0] = swd_make_vehicle_at(c, c->r[4], (int32_t)c->r[5], (int32_t)c->r[6]); }

/* 0x8C078F60: a player's, or one of the computer's. It begins where the example with its number is. */
uint32_t swd_make_vehicle(kr_ctx *c, int32_t number) {
    ENTER(0x8c078f60u);
    FRAME(8);
    uint32_t example = swd_numbered(c, EXAMPLES, number, 0);
    return swd_make_vehicle_at(c, example, *VIEW(int8_t, VEHICLE_OF + (uint32_t)(number < 0 ? ~number : number + 1)), number);
}
PORT(8c078f60) { c->r[0] = swd_make_vehicle(c, (int32_t)c->r[4]); }

/* ---- every tick --------------------------------------------------------------------------------------------------------------- */

/* 0x8C082EC0 */
void swd_follow(kr_ctx *c, uint32_t vehicle) {
    ENTER(0x8c082ec0u);
    FRAME(12);
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    const float *at = &v->is.at.m[12];
    vector *seen = &v->is.place;
    if (!(v->is.flags & CAMERA_STAYS) && v->power != CLOAKED) {
        if (v->is.number < 0 || v->state & CAMERA_FOLLOWS) {
            float much = (float)v->follow;
            seen->x += (at[0] - seen->x) * much * (1.0f / 256.0f);
            seen->y += (at[1] - seen->y) * much * (1.0f / 256.0f);
            seen->z += (at[2] - seen->z) * much * (1.0f / 256.0f);
        } else {
            memcpy(seen, at, sizeof *seen);
        }
    }
    v->fast = swd_length(c, &v->speed);
    const float *ahead = &v->is.at.m[8];
    v->ahead = ahead[2] * v->speed.z + (ahead[0] * v->speed.x + ahead[1] * v->speed.y);
}
PORT(8c082ec0) { swd_follow(c, c->r[4]); }

/* 0x8C082620: how its engine sounds */
void swd_engine_sounds(kr_ctx *c, uint32_t vehicle, uint32_t wishes) {
    ENTER(0x8c082620u);
    FRAME(12);
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    uint32_t forward = wishes & 1u;
    v->pitch += within(v->fast * 1.5f + 0.8f - v->pitch, 0.125f);
    swd_set_pitch(c, v->is.sound, v->pitch);
    if (forward) v->volume = 1.0f > v->volume + 0.03125f ? v->volume + 0.03125f : 1.0f;
    else v->volume = v->volume - 0.03125f > 0.5f ? v->volume - 0.03125f : 0.5f;
    swd_set_volume(c, v->is.sound, v->volume);
}
PORT(8c082620) { swd_engine_sounds(c, c->r[4], c->r[5]); }

/* 0x8C0801C0: who has left the arena turns round, and gets back to the last ground on the way to its middle */
void swd_back_from_edge(kr_ctx *c, uint32_t vehicle) {
    ENTER(0x8c0801c0u);
    FRAME(68);
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    float *at = &v->is.at.m[12];
    v->speed.x = -v->speed.x;
    v->speed.y = -v->speed.y;
    v->speed.z = -v->speed.z;
    at[0] += v->speed.x + v->speed.x;
    at[1] += v->speed.y + v->speed.y;
    at[2] += v->speed.z + v->speed.z;
    if (ground_at(c, at[0], at[2]) != GROUND_EDGE) return;
    vector step = {(*VIEW(float, CLIP_FROM_X) + *VIEW(float, CLIP_TO_X)) * 0.5f - at[0], 0.0f,
                   (*VIEW(float, CLIP_FROM_Z) + *VIEW(float, CLIP_TO_Z)) * 0.5f - at[2]};
    float x = at[0], z = at[2];
    swd_direction(c, &step, &step);
    for (;;) {
        x += step.x;
        z += step.z;
        if (ground_at(c, x, z) != GROUND_EDGE) break;
        SPEND(11);
    }
    at[0] = swd_floor(c, x) + 0.5f;
    at[2] = swd_floor(c, z) + 0.5f;
}
PORT(8c0801c0) { swd_back_from_edge(c, c->r[4]); }

/* 0x8C083900: falls and tumbles. Each corner of its bounds that is in the ground is pushed out of it and rubs on it. */
void swd_tumble(kr_ctx *c, uint32_t vehicle) {
    ENTER(0x8c083900u);
    FRAME(156);
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    const vector *low = VIEW(vector, v->is.bounds + 4u), *high = VIEW(vector, v->is.bounds + 16u);
    const float *at = &v->is.at.m[12];
    vector push = {0.0f, *VIEW(float, GRAVITY), 0.0f}, turn = {0.0f, 0.0f, 0.0f};
    for (int i = 0; i < 8; i++) {
        if (i) SPEND(192);
        vector corner = {i & 1 ? high->x : low->x, i & 4 ? high->y : low->y, i & 2 ? high->z : low->z};
        uint32_t kind;
        swd_place(c, &v->is.at, &corner, &corner);
        float deep = corner.y - swd_height_under(c, vehicle, &corner, NULL, &kind);
        if (!(deep > 0.0f)) continue;
        vector rub = {within(-v->speed.x * 0.25f, 0.0006103515625f), -deep * 0.0078125f,
                      within(-v->speed.z * 0.25f, 0.0006103515625f)};
        if (v->speed.y > 0.0f) rub.y -= v->speed.y * 0.25f;
        push.x += rub.x;
        push.y += rub.y;
        push.z += rub.z;
        turn.x += (rub.z * (corner.y - at[1]) - rub.y * (corner.z - at[2])) * 256.0f;
        turn.y += ((corner.z - at[2]) * rub.x - rub.z * (corner.x - at[0])) * 256.0f;
        turn.z += ((corner.x - at[0]) * rub.y - (corner.y - at[1]) * rub.x) * 256.0f;
    }
    swd_turn_back(c, &v->is.at, &turn, &turn);
    swd_add_drag(v, &push);
    swd_push_and_go(c, vehicle, &push, &turn);
    v->spin.x -= v->spin.x * 0.03125f;
    v->spin.y -= v->spin.y * 0.03125f;
    v->spin.z -= v->spin.z * 0.03125f;
}
PORT(8c083900) { swd_tumble(c, c->r[4]); }

/* 0x8C083C00: so does one that nobody drives any more */
void swd_fall(kr_ctx *c, uint32_t vehicle) {
    ENTER(0x8c083c00u);
    FRAME(8);
    swd_tumble(c, vehicle);
    const struct object *o = VIEW(struct object, vehicle);
    if (o->number < 0 && ground_at(c, o->at.m[12], o->at.m[14]) == GROUND_EDGE) swd_back_from_edge(c, vehicle);
    swd_follow(c, vehicle);
}
PORT(8c083c00) { swd_fall(c, c->r[4]); }

/* Against a wall that is steeper along one axis of the map than along the other: stops the vehicle along that axis, and
 * puts the foot on the near side of the cell, where `foot` is its place in the world. */
static float push_along(float normal, float motion, float at_least) {
    if (at_least > fabsf(motion)) motion = 0.0f > motion ? -at_least : at_least;
    return (0.0f > normal) == (0.0f > motion) ? normal * 0.00048828125f : -motion;
}
static void hit_wall(kr_ctx *c, uint32_t vehicle, vector *foot, const vector *normal, const vector *motion, float at_least) {
    vector push = {0.0f, 0.0f, 0.0f};
    foot->y = VIEW(struct object, vehicle)->at.m[13];
    int along_x = fabsf(normal->x) > fabsf(normal->z);
    float slope = along_x ? normal->x : normal->z, *place = along_x ? &foot->x : &foot->z;
    *(along_x ? &push.x : &push.z) = push_along(slope, along_x ? motion->x : motion->z, at_least);
    swd_push_in_world(c, vehicle, &push, foot);
    float cell = swd_floor(c, *place);
    *place = slope > 0.0f ? cell + 1.0f : cell;
}

/* What is different about a walker */
struct way_to_drive {
    int feet, walker;
    float over_liquid;                              /* how far under the surface it still floats on it */
    float at_least;                                 /* how fast a foot counts as when it hits a wall */
    unsigned cycles;
};

static void drive(kr_ctx *c, uint32_t vehicle, const struct way_to_drive *how) {
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    vector push = {0.0f, 0.0f, 0.0f}, turn = {0.0f, 0.0f, 0.0f};
    matrix motion;
    v->on_its_back = 0;
    swd_motion(c, vehicle, &motion);
    v->is.flags &= ~(ON_SOMETHING | ON_GROUND);
    for (int i = 0; i < how->feet; i++) {
        if (i) SPEND(how->cycles);
        struct foot *f = &v->feet[i];
        vector at, normal;
        uint32_t kind;
        swd_place(c, &v->is.at, &f->at, &at);
        float ground = swd_height_under(c, vehicle, &at, &normal, &kind), liquid = *VIEW(float, LIQUID);
        if (liquid != 0.0f && *VIEW(float, LIQUID_END) > at.z && ground > liquid + how->over_liquid) {
            normal = (vector){0.0f, -1.0f, 0.0f};
            ground = liquid + how->over_liquid;
        }
        float gap = (at.y - ground) * normal.y;
        if (!(f->reach > gap)) {
            f->gap = f->reach;
            continue;
        }
        if (f->gap > gap && normal.y > -0.75f && kind && !VIEW(struct ground, kind)->soft) {
            vector moves;
            float y = at.y;
            swd_place(c, &motion, &f->at, &moves);
            hit_wall(c, vehicle, &at, &normal, &moves, how->at_least);
            gap = swd_height_under(c, vehicle, &at, NULL, NULL) - y;
            if (gap > f->reach) continue;
        }
        float much = (gap - f->reach) * (1.0f / 4096.0f) * (float)f->spring;
        if (gap > 0.0f || gap > f->gap) much += (gap - f->gap) * (1.0f / 4096.0f) * (float)f->damping;
        else much += (gap - f->gap) * 0.25f;
        f->gap = gap;
        push.y += much;
        turn.x -= f->at.z * much * 256.0f;
        if (!how->walker) turn.z += f->at.x * much * 256.0f;
        v->is.flags |= kind ? ON_SOMETHING | ON_GROUND : ON_SOMETHING;
    }
    swd_turn(c, &v->is.at, &push, &push);

    const float *ahead = &v->is.at.m[8];
    float throttle = (float)v->throttle;
    if (0.0f > throttle && 0.0f > v->ahead) throttle = -throttle;       /* That only stops it: it never drives backwards. */
    push.x += ahead[0] * throttle * (1.0f / 24576.0f);
    push.z += throttle * ahead[2] * (1.0f / 24576.0f);
    push.y += *VIEW(float, GRAVITY);
    vector along = {ahead[0], 0.0f, ahead[2]};
    swd_unit_of(c, &along, &along);
    float rolls = v->speed.x * along.x + along.z * v->speed.z;          /* It does not go sideways for long. */
    push.x += (along.x * rolls - v->speed.x) * 0.0625f;
    push.z += (rolls * along.z - v->speed.z) * 0.0625f;
    swd_add_drag(v, &push);
    swd_push_and_go(c, vehicle, &push, &turn);

    float turns = v->steer * v->turns;
    v->spin.x -= v->spin.x * 0.0625f;
    if (how->walker) {
        v->spin.y += turns * 0.0625f - 0.125f * v->spin.y;
        v->spin.z += turns * *VIEW(float, WALKER_LEAN(vehicle)) - v->is.at.m[1] * 0.0078125f - v->spin.z * 0.0625f;
    } else {
        v->spin.y += turns * 0.25f - 0.125f * v->spin.y;
        v->spin.z -= v->spin.z * 0.0625f;
    }
}

/* 0x8C083D80 and 0x8C0844A0: on four feet and on two. One that lies on its back tumbles, and after a second it helps itself
 * up. */
void swd_drive_on_four(kr_ctx *c, uint32_t vehicle) {
    ENTER(0x8c083d80u);
    FRAME(316);
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    if (v->is.at.m[5] > 0.125f) {
        drive(c, vehicle, &(struct way_to_drive){4, 0, 0.625f, 0.0f, 426});
        return;
    }
    if (++v->on_its_back > 60) {
        if (0.015625f > fabsf(v->is.at.m[5])) v->spin.x += 0.03125f;
        v->spin.z += 0.03125f;
    }
    swd_tumble(c, vehicle);
}
void swd_drive_on_two(kr_ctx *c, uint32_t vehicle) {
    ENTER(0x8c0844a0u);
    FRAME(312);
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    if (v->is.at.m[5] > 0.00390625f) {
        drive(c, vehicle, &(struct way_to_drive){2, 1, 0.0f, 0.015625f, 442});
        return;
    }
    if (++v->on_its_back > 60) v->spin.z += 0.03125f;
    swd_tumble(c, vehicle);
}
PORT(8c083d80) { swd_drive_on_four(c, c->r[4]); }
PORT(8c0844a0) { swd_drive_on_two(c, c->r[4]); }

/* 0x8C0831E0: a simpler way for one that has no feet: it always is where the ground is. */
void swd_drive_simply(kr_ctx *c, uint32_t vehicle) {
    ENTER(0x8c0831e0u);
    FRAME(36);
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    const float *ahead = &v->is.at.m[8];
    v->fast = (float)(v->throttle * 128) * (1.0f / 65536.0f);
    v->speed = (vector){0.0f, 0.0f, 0.0f};
    v->is.angles.y += v->fast * v->steer * 0.0625f;
    v->is.place.x += v->fast * ahead[0];
    v->is.place.y += v->fast * ahead[1];
    v->is.place.z += v->fast * ahead[2];
    vector normal;
    v->is.place.y = swd_height_under(c, vehicle, &v->is.place, &normal, NULL) - v->hover;
    float level = swd_root(c, normal.x * normal.x + normal.z * normal.z);
    v->is.angles.x = (float)swd_angle(c, level, -normal.y);
    swd_put_in_place(c, vehicle);
}
PORT(8c0831e0) { swd_drive_simply(c, c->r[4]); }
