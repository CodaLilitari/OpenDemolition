/* OpenDemolition's port: the cameras. One follows a vehicle: every tick it goes a quarter of the way to where it shall be.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "camera.h"
#include "terrain.h"
#include "vehicles.h"

#include <math.h>

#define IS_CAMERA  0x8C08C000u                      /* method */

static float cosine(uint32_t turn) { return kr_turn_sine(turn + 0x4000u); }
static vector direction(uint32_t aside, float up) {
    return (vector){kr_turn_sine(aside), -kr_turn_sine((uint32_t)whole(up)), cosine(aside)};
}

/* ---- a flight ------------------------------------------------------------------------------------------------------------------- */

static const struct flight_point *point_of(const struct flight *f, uint32_t which) {
    return VIEW(struct flight_point, f->points + 16u * which);
}
static const struct flight_turn *turn_of(const struct flight *f, uint32_t which) {
    return VIEW(struct flight_turn, f->turns + 4u * which);
}
static vector between_turns(const struct flight_turn *a, const struct flight_turn *b) {
    return (vector){(float)(int16_t)(b->y - a->y), (float)(int16_t)(b->x - a->x), 0.0f};
}
static vector times(vector v, float by) { return (vector){v.x * by, v.y * by, v.z * by}; }

/* The curve from one place to another that begins and ends as fast as it is said. `way` is from b to a. */
static void set_cubic(struct cubic3 *f, vector twice, vector three_times, vector leaves, vector arrives, vector a) {
    f->three = (vector){twice.x + leaves.x + arrives.x, twice.y + leaves.y + arrives.y, twice.z + leaves.z + arrives.z};
    f->two = (vector){three_times.x - (leaves.x + leaves.x) - arrives.x, three_times.y - (leaves.y + leaves.y) - arrives.y,
                      three_times.z - (leaves.z + leaves.z) - arrives.z};
    f->one = leaves;
    f->none = a;
}

/* 0x8C08C9C0: the stretch from a point to the next. It leaves the first point as fast as it goes from the one before that
 * to the one behind it, and gets to the second likewise, but for one slip: that is not measured by how long it takes. */
static void next_stretch(kr_ctx *c, uint32_t flight) {
    ENTER(0x8c08c9c0u);
    struct flight *f = EDIT(struct flight, flight);
    const struct flight_point *p = point_of(f, f->which);
    vector leaves = {0, 0, 0}, arrives = {0, 0, 0}, turn_leaves = {0, 0, 0}, turn_arrives = {0, 0, 0};
    if (f->which) {
        float before = p[-1].time, part = p[0].time - before;
        if (f->which > 1) before = before - p[-2].time;
        part = part / before;
        leaves = (vector){(p[1].place.x - p[-1].place.x) * part, (p[1].place.y - p[-1].place.y) * part,
                          (p[1].place.z - p[-1].place.z) * part};
        if (f->turns) turn_leaves = times(between_turns(turn_of(f, f->which) - 1, turn_of(f, f->which) + 1), part);
    }
    if (p[1].time != 0.0f) {
        arrives = (vector){p[2].place.x - p[0].place.x, p[2].place.y - p[0].place.y, p[2].place.z - p[0].place.z};
        if (f->turns) turn_arrives = between_turns(turn_of(f, f->which), turn_of(f, f->which) + 2);
    }
    const vector *a = &p[0].place, *b = &p[1].place;
    vector twice = {a->x + a->x - (b->x + b->x), a->y + a->y - (b->y + b->y), a->z + a->z - (b->z + b->z)};
    vector three_times = {a->x * -3.0f + b->x * 3.0f, a->y * -3.0f + b->y * 3.0f, a->z * -3.0f + b->z * 3.0f};
    set_cubic(&f->place, twice, three_times, leaves, arrives, *a);
    if (!f->turns) return;
    const struct flight_turn *t = turn_of(f, f->which);
    vector way = between_turns(t + 1, t), from = {(float)t->y, (float)t->x, 0.0f};
    set_cubic(&f->turn, (vector){way.x + way.x, way.y + way.y, 0.0f}, (vector){way.x * -3.0f, way.y * -3.0f, 0.0f}, turn_leaves,
              turn_arrives, from);
    f->turn.three.z = f->turn.two.z = f->turn.one.z = f->turn.none.z = 0.0f;
}
PORT(8c08c9c0) { next_stretch(c, c->r[4]); }

/* 0x8C08CD40 and 0x8C08CD60 */
static void set_flight(kr_ctx *c, uint32_t flight, uint32_t points, uint32_t turns) {
    ENTER(0x8c08cd40u);
    FRAME(4);
    struct flight *f = EDIT(struct flight, flight);
    f->points = points;
    f->turns = turns;
    f->which = 0;
    f->time = 0;
    next_stretch(c, flight);
}
static void free_flight(kr_ctx *c, uint32_t flight) {
    ENTER(0x8c08cd60u);
    FRAME(16);
    struct flight *f = EDIT(struct flight, flight);
    swd_free(c, f->points);
    f->points = 0;
    swd_free(c, f->turns);
    f->turns = 0;
}
PORT(8c08cd40) { set_flight(c, c->r[4], c->r[5], c->r[6]); }
PORT(8c08cd60) { free_flight(c, c->r[4]); }

/* 0x8C08CDA0: so many ticks later. Returns whether it goes on; at the end the place is the last point. */
static float on_curve(float three, float two, float one, float none, float t) {
    float square = t * t, cube = square * t;
    return one * t + (three * cube + two * square) + none;
}
static int fly_on(kr_ctx *c, vector *place, vector *turn, uint32_t flight, uint32_t ticks) {
    ENTER(0x8c08cda0u);
    FRAME(20);
    struct flight *f = EDIT(struct flight, flight);
    f->time = (uint16_t)(f->time + ticks);
    uint32_t time = f->time;
    if ((float)time > point_of(f, f->which)->time) {
        const struct flight_point *next = point_of(f, ++f->which);
        if (next->time == 0.0f) {
            *place = next->place;
            return 0;
        }
        next_stretch(c, flight);
    }
    int32_t began = f->which ? whole(point_of(f, f->which)[-1].time) : 0;
    float part = (float)((int32_t)time - began) / (point_of(f, f->which)->time - (float)began);
    const struct cubic3 *p = &f->place, *a = &f->turn;
    place->x = on_curve(p->three.x, p->two.x, p->one.x, p->none.x, part);
    place->y = on_curve(p->three.y, p->two.y, p->one.y, p->none.y, part);
    place->z = on_curve(p->three.z, p->two.z, p->one.z, p->none.z, part);
    if (!turn) return 1;
    turn->x = (float)whole(on_curve(a->three.y, a->two.y, a->one.y, a->none.y, part));
    turn->y = (float)whole(on_curve(a->three.x, a->two.x, a->one.x, a->none.x, part));
    turn->z = 0.0f;
    return 1;
}
PORT(8c08cda0) {
    uint32_t place = c->r[4];
    c->r[0] = fly_on(c, EDIT(vector, place), c->r[5] ? EDIT(vector, c->r[5]) : NULL, c->r[6], c->r[7]) ? place : 0;
}

/* ---- the camera ------------------------------------------------------------------------------------------------------------------------ */

/* 0x8C08C600 */
void swd_look_at(kr_ctx *c, uint32_t object, float x, float y, float z) {
    ENTER(0x8c08c600u);
    FRAME(24);
    struct object *o = EDIT(struct object, object);
    float dx = x - o->at.m[12], dy = y - o->at.m[13], dz = z - o->at.m[14];
    o->angles.y = (float)swd_angle(c, dx, dz);
    o->angles.x = (float)swd_angle(c, -dy, sqrtf(dx * dx + dz * dz));
}
PORT(8c08c600) { swd_look_at(c, c->r[4], kr_f(c, 4), kr_f(c, 5), kr_f(c, 6)); }

/* Where it shall go now, from where the vehicle is, and how fast */
static void go(kr_ctx *c, struct camera *k, const matrix *there) {
    float reach = k->reach;
    vector way;
    if (k->is.flags & GOES_ROUND) {
        float away = k->away + 0.03492499515414238f;
        k->away = 10.9375f > away ? away : 10.9375f;
        k->aside += 136.0f;
        way = direction((uint32_t)whole(k->aside), k->up);
    } else if (k->is.flags & TURNS_WITH_IT) {
        way = direction((uint32_t)whole(k->aside), k->up);
        swd_turn(c, there, &way, &way);
    } else {
        way = direction((uint32_t)whole((float)swd_turn_y(c, there) + k->aside), k->up);
    }
    vector *place = &k->is.place;
    way = (vector){there->m[12] - way.x * k->away - place->x, there->m[13] - way.y * k->away - place->y,
                   there->m[14] - way.z * k->away - place->z};
    float far = swd_length(c, &way);
    if (0.0f > reach) {
        place->x += way.x;
        place->y += way.y;
        place->z += way.z;
        return;
    }
    float near = 0.5f * reach;
    if (!(far > near && (far - near) / far > 0.0625f)) k->is.flags &= ~(uint32_t)IS_BEHIND;
    place->x = way.x * 0.25f + place->x;
    place->y = way.y * 0.25f + place->y;
    place->z = way.z * 0.25f + place->z;
}

static void follow(kr_ctx *c, uint32_t camera, struct camera *k, uint32_t ticks) {
    const matrix *there = VIEW(matrix, swd_in_world(c, k->vehicle));
    vector *place = &k->is.place;
    if (k->is.flags & IN_FLIGHT) {
        vector turn;
        uint32_t flight = camera + (uint32_t)offsetof(struct camera, flight);
        if (fly_on(c, place, &turn, flight, ticks)) {
            k->is.angles = turn;
        } else {
            free_flight(c, flight);
            k->is.flags &= ~(uint32_t)(IN_FLIGHT | LOOKS_AWAY);
        }
    } else if (k->is.flags & FLIES_BY) {
        place->x += k->flies.x;
        place->y += k->flies.y;
        place->z += k->flies.z;
    } else {
        go(c, k, there);
    }
    /* Over the ground, but not while the vehicle is below it */
    if (k->is.flags & OVER_GROUND && swd_height_at(c, there->m[12], there->m[14]) > there->m[13]) {
        float height = swd_height_at(c, place->x, place->z) - 0.5f;
        if (!(height > place->y)) place->y = height;
    }
    if ((k->is.flags & (IN_FLIGHT | LOOKS_AWAY)) != (IN_FLIGHT | LOOKS_AWAY)) {
        swd_look_at(c, camera, there->m[12], there->m[13], there->m[14]);
        k->is.angles.x += k->down;
    }
    swd_put_in_place(c, camera);
}

/* 0x8C08C000 */
PORT(8c08c000) {
    ENTER(0x8c08c000u);
    FRAME(84);
    uint32_t camera = c->r[4];
    struct camera *k = EDIT(struct camera, camera);
    switch (c->r[5]) {
    case TICK:
        follow(c, camera, k, c->r[6]);
        break;
    case TIME_IS_UP: {                              /* From now on this is the vehicle's. */
        struct vehicle *v = EDIT(struct vehicle, k->vehicle);
        k->is.flags &= ~(uint32_t)(IN_FLIGHT | FLIES_BY);
        if (v->camera != camera) {
            swd_set_timer(c, v->camera, 0);
            v->camera = camera;
        }
        break;
    }
    case END:
        if (k->is.flags & IN_FLIGHT) free_flight(c, camera + (uint32_t)offsetof(struct camera, flight));
        break;
    }
    c->r[0] = 0;
}

/* 0x8C08C440, 0x8C08C500, 0x8C08C5A0 and 0x8C08C680 */
void swd_set_view(kr_ctx *c, uint32_t camera) {
    ENTER(0x8c08c440u);
    FRAME(4);
    struct camera *k = EDIT(struct camera, camera);
    uint32_t views = *VIEW(uint32_t, VIEW_COUNT);
    if (views <= 3) {
        k->up = views == 1 ? -2548.0f : views == 3 ? -2048.0f : -4096.0f;
        k->down = views == 1 ? 1274.0f : views == 3 ? 1456.0f : 2548.0f;
    }
    swd_send(c, k->vehicle, HAS_CAMERA, camera);
}
void swd_camera_follows(kr_ctx *c, uint32_t camera) {
    ENTER(0x8c08c500u);
    FRAME(4);
    struct camera *k = EDIT(struct camera, camera);
    uint32_t views = *VIEW(uint32_t, VIEW_COUNT);
    k->aside = 0.0f;
    k->away = (views == 0 ? 1.0f : views == 3 ? 2.03125f : 1.25f) + VIEW(struct object, k->vehicle)->radius;
    k->unknown_c4 = 0.1746249794960022f;
    k->reach = 3.125f;
    swd_set_view(c, camera);
}
uint32_t swd_make_camera(kr_ctx *c, uint32_t vehicle, int32_t strength) {
    ENTER(0x8c08c5a0u);
    FRAME(16);
    uint32_t camera = swd_make_empty(c, sizeof(struct camera));
    struct camera *k = EDIT(struct camera, camera);
    k->vehicle = vehicle;
    k->is.strength = (int16_t)strength;
    k->is.method = IS_CAMERA;
    k->is.flags |= OVER_GROUND;
    swd_camera_follows(c, camera);
    return camera;
}
void swd_camera_jumps(kr_ctx *c, uint32_t camera) {
    ENTER(0x8c08c680u);
    FRAME(16);
    struct camera *k = EDIT(struct camera, camera);
    const matrix *there = VIEW(matrix, swd_in_world(c, k->vehicle));
    vector way = direction((uint32_t)whole((float)swd_turn_y(c, there) + k->aside), k->up);
    k->is.place = (vector){there->m[12] - k->away * way.x, there->m[13] - k->away * way.y, there->m[14] - k->away * way.z};
    swd_look_at(c, camera, there->m[12], there->m[13], there->m[14]);
    k->is.angles.x += k->down;
    swd_put_in_place(c, camera);
}

/* With several views it stands farther away, and with some of them lower. All of them follow in the same way, a quarter of what is left
 * with every tick, so it is behind its vehicle in the same direction. */
static float steep(kr_ctx *c, const vector *from, const vector *to) {
    float dx = to->x - from->x, dz = to->z - from->z;
    return (float)swd_angle(c, from->y - to->y, sqrtf(dx * dx + dz * dz));
}
void swd_camera_for_one(kr_ctx *c, uint32_t camera) {
    struct camera *k = EDIT(struct camera, camera);
    if (k->is.flags & (IN_FLIGHT | FLIES_BY | GOES_ROUND)) return;
    const matrix *there = VIEW(matrix, swd_in_world(c, k->vehicle));
    vector to = *PLACE_IN(there), *place = &k->is.place;
    float away = k->away, up = k->up, aside = k->aside, reach = k->reach, down = k->down, looks_down = steep(c, place, &to);
    swd_camera_follows(c, camera);                  /* VIEW_COUNT is 0 */
    k->aside = aside;
    k->reach = reach;
    float nearer = k->away / away;
    place->x = to.x + (place->x - to.x) * nearer;
    place->z = to.z + (place->z - to.z) * nearer;
    if (k->is.flags & TURNS_WITH_IT) place->y = to.y + (place->y - to.y) * nearer;
    else place->y += kr_turn_sine((uint32_t)whole(k->up)) * k->away - kr_turn_sine((uint32_t)whole(up)) * away;
    if (k->is.flags & OVER_GROUND && swd_height_at(c, to.x, to.z) > to.y) {
        float height = swd_height_at(c, place->x, place->z) - 0.5f;
        if (!(height > place->y)) place->y = height;
    }
    k->is.angles.x += steep(c, place, &to) - looks_down + k->down - down;
    swd_put_in_place(c, camera);
}
PORT(8c08c440) { swd_set_view(c, c->r[4]); }
PORT(8c08c500) { swd_camera_follows(c, c->r[4]); }
PORT(8c08c5a0) { c->r[0] = swd_make_camera(c, c->r[4], (int32_t)c->r[5]); }
PORT(8c08c680) { swd_camera_jumps(c, c->r[4]); }

/* 0x8C08C740. The original can also be told to look along a row of turns between the first and the last direction, but forgets
 * to work out how far those are apart. Nothing in the game asks for it. */
static struct flight_turn turn_to(kr_ctx *c, const vector *v) {
    int32_t aside = swd_angle(c, v->x, v->z);
    float flat = swd_root(c, v->z * v->z + v->x * v->x);
    return (struct flight_turn){(int16_t)aside, (int16_t)-swd_angle(c, v->y, flat)};
}
void swd_begin_flight(kr_ctx *c, uint32_t camera, uint32_t points, uint32_t directions) {
    ENTER(0x8c08c740u);
    FRAME(72);
    struct camera *k = EDIT(struct camera, camera);
    uint32_t flight = camera + (uint32_t)offsetof(struct camera, flight), turns = 0;
    if (k->is.flags & IN_FLIGHT) free_flight(c, flight);
    if (directions) {
        uint32_t last = 0;
        for (; VIEW(struct flight_point, points + 16u * last)->time != 0.0f; last++)
            if (last) SPEND(7);
        turns = swd_allocate(c, 4u * (last + 1u));
        for (uint32_t i = 0; i <= last; i++) {
            if (i) SPEND(29);
            *EDIT(struct flight_turn, turns + 4u * i) = turn_to(c, VIEW(vector, directions + 16u * i));
        }
        struct flight_turn *end = EDIT(struct flight_turn, turns + 4u * last);
        end->x = (int16_t)whole((float)end->x + k->down);
        k->is.flags |= LOOKS_AWAY;
    }
    set_flight(c, flight, points, turns);
    k->is.flags |= IN_FLIGHT | IS_BEHIND;
}
PORT(8c08c740) { swd_begin_flight(c, c->r[4], c->r[5], c->r[6]); }

/* 0x8C079F80 */
void swd_fly_to(kr_ctx *c, uint32_t camera, uint32_t object, int32_t ticks, uint32_t ahead) {
    ENTER(0x8c079f80u);
    FRAME(80);
    uint32_t points = swd_allocate(c, 3 * sizeof(struct flight_point));
    const struct camera *k = VIEW(struct camera, camera);
    vector from = k->is.place, to = VIEW(struct object, object)->place;
    struct flight_point *p = kr_port_edit(points, 3 * sizeof *p);
    p[0] = (struct flight_point){from, (float)(ticks / 2)};
    p[1] = (struct flight_point){{(to.x - from.x) * 0.5f + from.x, (to.y > from.y ? from.y : to.y) - 3.125f,
                                  (to.z - from.z) * 0.5f + from.z}, (float)ticks};
    p[2] = (struct flight_point){to, 0.0f};
    const struct object *v = VIEW(struct object, k->vehicle);
    struct { vector v; float unused; } *look = kr_port_edit(IN_FRAME(0), 48);
    look[0].v = (vector){k->is.at.m[8], k->is.at.m[9], k->is.at.m[10]};
    look[2].v = (vector){v->at.m[12] - to.x, v->at.m[13] - to.y, v->at.m[14] - to.z};
    look[1].v = ahead ? (vector){to.x - p[1].place.x, to.y - p[1].place.y, to.z - p[1].place.z} : look[2].v;
    swd_begin_flight(c, camera, points, IN_FRAME(0));
}
PORT(8c079f80) { swd_fly_to(c, c->r[4], c->r[5], (int32_t)c->r[6], c->r[7]); }
