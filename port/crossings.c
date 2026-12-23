/* OpenDemolition's port: the net of roads, as it comes from an arena's file.
 *
 * Crossings are points on the map with a number, and curves go from one to another (curves.c). What drives along a route uses
 * the curves themselves. Those that have a road get bands of points in pairs that lie on the ground (roads.c), each no longer
 * than 16 cells, so that what is out of sight need not be drawn. Where roads meet there can be a model with arms, and then a road
 * begins at the arm that points its way. Without one the narrower road ends at the edge of the wider one.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "curves.h"
#include "files.h"
#include "loading.h"
#include "objects.h"
#include "models.h"
#include "roads.h"
#include "terrain.h"

#include <math.h>

#define WHOLE (1.0f / 65536.0f)                     /* numbers in the file have 16 bits behind the point */
static uint32_t kind_at(uint32_t which) { return *VIEW(uint32_t, ROAD_KINDS) + which * (uint32_t)sizeof(struct road_kind); }
static uint32_t end_at(uint32_t which) { return *VIEW(uint32_t, ENDS) + 4u * which; }

/* ---- from the file ---------------------------------------------------------------------------------------------------------------- */

/* 0x8C06E9A0 */
void swd_read_road(kr_ctx *c, uint32_t data, int32_t bytes) {
    ENTER(0x8c06e9a0u);
    FRAME(36);
    uint32_t at = IN_FRAME(0), kind = kind_at(0);
    *EDIT(uint32_t, at) = data;
    while (VIEW(struct road_kind, kind)->width != 0.0f) {
        kind += (uint32_t)sizeof(struct road_kind);
        if (VIEW(struct road_kind, kind)->width != 0.0f) SPEND(5);
    }
    struct road_kind *k = EDIT(struct road_kind, kind);
    k->width = (float)(int32_t)swd_next_number(c, at) * WHOLE;
    k->length = (float)(int32_t)swd_next_number(c, at) * WHOLE;
    k->unknown = swd_next_half(c, at);
    k->unknown_too = (uint16_t)swd_next_half(c, at);
    k->across = swd_root(c, k->length * k->length + k->width * k->width);
    k->area = k->width * k->length * 0.0078125f;
    if (bytes > 12) ON_STACK(4) swd_load_pictures(c, *VIEW(uint32_t, at), bytes - 12, kind + 4u, kind + 8u, kind);
}
PORT(8c06e9a0) { swd_read_road(c, c->r[4], (int32_t)c->r[5]); }

/* A crossing's model lies on the ground as well, point for point, and is as light as the ground is in its middle. */
static void lay_model(kr_ctx *c, struct curve_end *e) {
    e->model = swd_model_of(c, e->kit, e->piece);
    uint32_t *flags = EDIT(uint32_t, e->model + 12u);
    *flags = (*flags & ~1u) | 4u;                   /* It has light of its own. */
    const struct shape *shape = VIEW(struct shape, *VIEW(uint32_t, e->model));
    uint32_t from = shape->points, to = swd_allocate(c, shape->point_room * 12u);
    *EDIT(uint32_t, e->model + 20u) = to;
    uint32_t lights = swd_allocate(c, shape->point_count * 16u);
    *EDIT(uint32_t, e->model + 40u) = lights;
    for (uint32_t i = 0; (int32_t)i < (int32_t)shape->point_count; i++) {
        if (i) SPEND(93);
        const vector *p = VIEW(vector, from + 12u * i);
        vector *q = EDIT(vector, to + 12u * i);
        uint32_t shade = swd_shade_at(c, e->place.x, e->place.z) & 255u, turn = (uint32_t)whole(e->turn);
        float sine = kr_turn_sine(turn), cosine = kr_turn_sine(turn + 0x4000u);
        q->x = cosine * p->x + p->z * sine;
        q->z = -sine * p->x + p->z * cosine;
        q->y = swd_height_at(c, e->place.x + q->x, e->place.z + q->z) - e->place.y;
        *EDIT(argb, lights + 16u * i) = swd_shade(shade)->parts;
    }
}

/* 0x8C06EA80 */
void swd_read_crossing(kr_ctx *c, uint32_t data, int32_t bytes) {
    ENTER(0x8c06ea80u);
    FRAME(140);
    uint32_t at = IN_FRAME(64);
    *EDIT(uint32_t, at) = data;
    float x = (float)(int32_t)swd_next_number(c, at) * WHOLE, z = (float)(int32_t)swd_next_number(c, at) * WHOLE;
    uint32_t flags = swd_next_byte(c, at), count = swd_next_byte(c, at);
    uint32_t end = swd_allocate(c, 4u * count + (uint32_t)sizeof(struct curve_end));
    struct curve_end *e = EDIT(struct curve_end, end);
    e->place.x = x;
    e->place.z = z;
    e->flags = (uint8_t)flags;
    e->count = (uint8_t)count;
    e->steps = 0;
    if (flags & HAS_STEPS) {
        e->steps = (int16_t)swd_next_half(c, at);
        bytes -= 2;
    }
    if (flags & HAS_HEIGHT) {
        e->place.y = (float)(int32_t)swd_next_number(c, at) * WHOLE - 16.0f;
        bytes -= 4;
    } else {
        e->place.y = swd_height_at(c, x, z);
    }
    for (uint32_t i = 0; i < count; i++) {
        if (i) SPEND(4);
        *EDIT(uint32_t, end + 32u + 4u * i) = 0;
    }
    if (bytes > 10) {
        e->kit = *VIEW(uint32_t, KITS + 4u * (19u + swd_next_half(c, at)));
        e->piece = (uint16_t)swd_next_half(c, at);
        e->turn = (float)(int32_t)swd_next_half(c, at) * 65536.0f;
        lay_model(c, e);
    } else {
        e->model = 0;
    }
    uint32_t which = 0;
    while (*VIEW(uint32_t, end_at(which))) {
        SPEND(5);
        which++;
    }
    *EDIT(uint32_t, end_at(which)) = end;
}
PORT(8c06ea80) { swd_read_crossing(c, c->r[4], (int32_t)c->r[5]); }

static void begins_here(kr_ctx *c, uint32_t end, uint32_t curve) {
    uint32_t at = end + 32u;
    while (*VIEW(uint32_t, at)) {
        at += 4u;
        if (*VIEW(uint32_t, at)) SPEND(5);
    }
    *EDIT(uint32_t, at) = curve;
}

/* 0x8C06EDA0 */
void swd_read_curve(kr_ctx *c, uint32_t data, int32_t bytes) {
    ENTER(0x8c06eda0u);
    FRAME(28);
    uint32_t at = IN_FRAME(0);
    *EDIT(uint32_t, at) = data;
    uint32_t curve = swd_allocate(c, sizeof(struct curve));
    struct curve *v = EDIT(struct curve, curve);
    if (bytes == 22) {                              /* an older form of the same */
        v->road = (uint16_t)swd_next_byte(c, at);
        v->route = (int16_t)swd_next_byte(c, at);
        v->flags = 0;
    } else {
        v->road = (uint16_t)swd_next_half(c, at);
        v->route = (int16_t)swd_next_half(c, at);
        v->flags = (uint16_t)swd_next_half(c, at);
    }
    v->from = *VIEW(uint32_t, end_at(swd_next_half(c, at)));
    v->to = *VIEW(uint32_t, end_at(swd_next_half(c, at)));
    v->leaves.x = (float)(int32_t)swd_next_number(c, at) * WHOLE;
    v->leaves.z = (float)(int32_t)swd_next_number(c, at) * WHOLE;
    v->arrives.x = (float)(int32_t)swd_next_number(c, at) * WHOLE;
    v->arrives.z = (float)(int32_t)swd_next_number(c, at) * WHOLE;
    begins_here(c, v->from, curve);
    begins_here(c, v->to, curve);
    swd_make_curve(c, curve);
}
PORT(8c06eda0) { swd_read_curve(c, c->r[4], (int32_t)c->r[5]); }

/* ---- bands ------------------------------------------------------------------------------------------------------------------------ */

/* From here on a curve is what one draws with four points: it leaves the first towards the second, and gets to the last from
 * where the third is. */

/* 0x8C06D8A0 */
static uint32_t make_room(kr_ctx *c, uint32_t last) {
    ENTER(0x8c06d8a0u);
    FRAME(12);
    uint32_t road = swd_allocate(c, 32u * last + 64u);
    EDIT(struct road, road)->last = (int32_t)last;
    return road;
}
PORT(8c06d8a0) { c->r[0] = make_room(c, c->r[4]); }

/* 0x8C06D8E0: how wide it is in x or z, whichever is more. The game forgets the last point. */
static float how_wide(kr_ctx *c, const vector *p) {
    ENTER(0x8c06d8e0u);
    float left = p[0].x, right = p[0].x, low = p[0].z, high = p[0].z;
    for (int i = 1; i < 3; i++) {
        if (i > 1) SPEND(25);
        left = p[i].x > left ? left : p[i].x;
        right = right > p[i].x ? right : p[i].x;
        low = p[i].z > low ? low : p[i].z;
        high = high > p[i].z ? high : p[i].z;
    }
    return right - left > high - low ? right - left : high - low;
}
PORT(8c06d8e0) { kr_setf(c, 0, how_wide(c, kr_port_view(c->r[4], 48))); }

/* The curve as numbers: x and z of what is multiplied with the cube of the part of the way, with its square, with itself and with
 * nothing, all but the last in sixteenths. */
struct cubic { point three, two, one, none; };
static float cube_of(float a, float b, float d, float e) { return (((3.0f * b - a) - d * 3.0f) + e) * 0.0625f; }
static float square_of(float a, float b, float d) { return ((3.0f * a - b * 6.0f) + d * 3.0f) * 0.0625f; }
static float first_of(float a, float b) { return (a * -3.0f + 3.0f * b) * 0.0625f; }
static point here(const struct cubic *q, float t) {
    float square = t * t, cube = t * square;
    return (point){16.0f * (q->one.x * t + (q->three.x * cube + q->two.x * square)) + q->none.x,
                   16.0f * (q->one.z * t + (q->three.z * cube + q->two.z * square)) + q->none.z};
}
static point ahead(const struct cubic *q, float t) {
    float square = t * t;
    return (point){((q->three.x * 3.0f * square + (q->two.x + q->two.x) * t) + q->one.x) * 16.0f,
                   ((q->three.z * 3.0f * square + (q->two.z + q->two.z) * t) + q->one.z) * 16.0f};
}

/* How light it is on something that faces that way. The game asks up to four times for the same number. */
#define SUN 0x8C2143A0u                             /* vector: where the light comes from */
#define LIGHTEST 31.0f
static float shade_facing(kr_ctx *c, const vector *up) {
    const vector *sun = VIEW(vector, SUN);
    float light = (up->x * sun->x + up->y * sun->y + up->z * sun->z + 0.0f) * 32.0f;
    int times = 0.0f > light ? 2 : LIGHTEST > light ? 4 : 2;
    while (times--) ENTER(0x8c070880u);
    return 0.0f > light ? 0.0f : LIGHTEST > light ? light : LIGHTEST;
}

static struct road_point on_ground(kr_ctx *c, float x, float z, const vector *middle) {
    float height = swd_height_at(c, x, z);
    return (struct road_point){{x - middle->x, height - middle->y, z - middle->z}, (float)(int32_t)swd_shade_at(c, x, z)};
}

/* 0x8C06D940 */
static uint32_t make_band(kr_ctx *c, const vector *p, uint32_t kind, uint32_t flags) {
    ENTER(0x8c06d940u);
    FRAME(364);
    uint32_t room = IN_FRAME(128);
    UNSET_ROOM(room, 236);
    float most = *VIEW(float, room);                /* The game never sets it: it takes what is on its stack for a start. */
    const struct road_kind *k = VIEW(struct road_kind, kind);
    struct cubic q = {
        {cube_of(p[0].x, p[1].x, p[2].x, p[3].x), cube_of(p[0].z, p[1].z, p[2].z, p[3].z)},
        {square_of(p[0].x, p[1].x, p[2].x), square_of(p[0].z, p[1].z, p[2].z)},
        {first_of(p[0].x, p[1].x), first_of(p[0].z, p[1].z)},
        {p[0].x, p[0].z},
    };
    vector up;
    if (flags & OVER_SOMETHING) {                   /* How the ground faces below, but the game takes a height for z. */
        swd_smooth_slope_at(c, &up, p[0].x, p[0].y);
        swd_unit_of(c, &up, &up);
    }
    /* A pair for each stretch of the texture */
    uint32_t last = 0;
    for (float t = 0.0f; 1.0f > t;) {
        if (last) SPEND(56);
        point to = ahead(&q, t);
        t += k->length / swd_root(c, to.x * to.x + to.z * to.z);
        last++;
    }
    uint32_t road = make_room(c, last);
    struct road *r = EDIT(struct road, road);
    r->middle.x = (p[0].x + p[3].x) * 0.5f;
    r->middle.z = (p[0].z + p[3].z) * 0.5f;
    r->middle.y = swd_height_at(c, r->middle.x, r->middle.z);
    r->kind = kind;
    float t = 0.0f;
    for (uint32_t i = 0; i <= last; i++) {
        if (i) SPEND(530);
        point at = here(&q, t), to = ahead(&q, t);
        float length = swd_root(c, to.x * to.x + to.z * to.z);
        float x = to.x * k->width * 0.5f / length, z = to.z * k->width * 0.5f / length;
        point left = {at.x - z, at.z + x}, right = {z + at.x, at.z - x};
        struct road_point *pair = kr_port_edit(road + 32u + 32u * i, 32);
        if (flags & OVER_SOMETHING) {               /* It goes straight from one end's height to the other's. */
            float height = (float)whole((1.0f - t) * p[0].y + p[3].y * t) - r->middle.y;
            pair[0].place = (vector){left.x - r->middle.x, height, left.z - r->middle.z};
            pair[0].shade = shade_facing(c, &up);
            pair[1].place = (vector){right.x - r->middle.x, height, right.z - r->middle.z};
            pair[1].shade = shade_facing(c, &up);
        } else {
            pair[0] = on_ground(c, left.x, left.z, &r->middle);
            pair[1] = on_ground(c, right.x, right.z, &r->middle);
        }
        for (int side = 0; side < 2; side++) {
            float far = swd_squared(c, &pair[side].place);
            if (!(most > far)) most = far;
        }
        t = i == last - 1u ? 1.0f : t + k->length / length;
    }
    r->radius = swd_root(c, most);
    return road;
}
PORT(8c06d940) { c->r[0] = make_band(c, kr_port_view(c->r[4], 48), c->r[5], c->r[6]); }

/* 0x8C06E180: as one band or, if it is too long for that, as two halves */
static vector half_way(float ax, float az, float bx, float bz) { return (vector){(ax + bx) * 0.5f, 0.0f, (az + bz) * 0.5f}; }
static void make_bands(kr_ctx *c, const vector *p, uint32_t kind, uint32_t flags) {
    ENTER(0x8c06e180u);
    FRAME(124);
    if (16.0f > how_wide(c, p)) {
        uint32_t road = make_band(c, p, kind, flags);
        struct list *l = EDIT(struct list, ROADS);
        uint32_t last = l->last;
        l->last = road;
        *EDIT(uint32_t, last) = road;
        EDIT(struct road, road)->previous = last;
        EDIT(struct road, road)->next = ROADS + 4u;
        return;
    }
    vector middle = half_way(p[1].x, p[1].z, p[2].x, p[2].z), a[4], b[4];
    a[0] = p[0];
    a[1] = half_way(p[0].x, p[0].z, p[1].x, p[1].z);
    a[2] = half_way(a[1].x, a[1].z, middle.x, middle.z);
    b[3] = p[3];
    b[2] = half_way(p[2].x, p[2].z, p[3].x, p[3].z);
    b[1] = half_way(b[2].x, b[2].z, middle.x, middle.z);
    a[3] = half_way(a[2].x, a[2].z, b[1].x, b[1].z);
    a[3].y = (p[0].y + p[3].y) * 0.5f;
    b[0] = a[3];
    make_bands(c, a, kind, flags);
    make_bands(c, b, kind, flags);
}
PORT(8c06e180) { make_bands(c, kr_port_view(c->r[4], 48), c->r[5], c->r[6]); }

/* ---- where a road begins ---------------------------------------------------------------------------------------------------------- */

/* 0x8C06E300: takes away what is nearer than that to one of its ends. It looks for the place by halves. */
static void cut_off(kr_ctx *c, vector *p, uint32_t end, int32_t far) {
    ENTER(0x8c06e300u);
    float low = 0.0f, high = 1.0f, t = 0.5f;
    vector a[4], b[4];
    for (;;) {
        float s = 1.0f - t;
        point middle = {s * p[1].x + t * p[2].x, s * p[1].z + t * p[2].z};
        a[0] = p[0];
        a[1] = (vector){s * p[0].x + p[1].x * t, 0.0f, s * p[0].z + p[1].z * t};
        a[2] = (vector){s * a[1].x + middle.x * t, 0.0f, s * a[1].z + middle.z * t};
        b[3] = p[3];
        b[2] = (vector){p[3].x * t + p[2].x * s, 0.0f, t * p[3].z + p[2].z * s};
        b[1] = (vector){t * b[2].x + middle.x * s, 0.0f, t * b[2].z + middle.z * s};
        a[3] = b[0] = (vector){s * a[2].x + b[1].x * t, s * p[0].y + p[3].y * t, s * a[2].z + b[1].z * t};
        const vector *from = end ? &p[3] : &p[0];
        float x = a[3].x - from->x, z = a[3].z - from->z;
        int is_far = x * x + z * z > (float)(far * far);
        if (end ? is_far : !is_far) low = t;
        else high = t;
        t = (low + high) * 0.5f;
        if (!(high - low > WHOLE)) break;
        SPEND(208);
    }
    memcpy(p, end ? a : b, sizeof a);
}
PORT(8c06e300) { cut_off(c, kr_port_edit(c->r[4], 48), c->r[5], (int32_t)c->r[6]); }

/* The arm of a crossing's model that points as nearly as possible where a curve goes */
static vector arm_towards(kr_ctx *c, const struct curve_end *e, const point *way) {
    uint32_t pieces = VIEW(struct kit, e->kit)->pieces + 28u, turn = (uint32_t)whole(e->turn);
    float sine = kr_turn_sine(turn), cosine = kr_turn_sine(turn + 0x4000u), nearest = 0.0f;
    vector to = {way->x, 0.0f, way->z}, result = {0, 0, 0};
    for (uint32_t arm = VIEW(struct piece, pieces + 36u * e->piece)->child; arm != NONE;) {
        const struct piece *a = VIEW(struct piece, pieces + 36u * arm);
        vector at = {cosine * a->place.x + a->place.z * sine, 0.0f, -sine * a->place.x + a->place.z * cosine};
        float far = swd_length(c, &at), long_way = swd_length(c, &to);
        float same = (at.z * to.z + (at.x * to.x + at.y * to.y)) / (far * long_way);
        if (same > nearest) {
            nearest = same;
            result = at;
        }
        arm = a->next;
        if (arm != NONE) SPEND(94);
    }
    return result;
}

/* How far a road reaches into the crossing where another one, whose number is lower, goes through */
static float edge_of_others(kr_ctx *c, const struct curve *v, uint32_t end) {
    float most = 0.0f;
    for (uint32_t left = VIEW(struct curve_end, end)->count, at = end + 32u; left; left--, at += 4u) {
        const struct curve *other = VIEW(struct curve, *VIEW(uint32_t, at));
        if (v->route > other->route) {
            float half = VIEW(struct road_kind, kind_at(other->road))->width * 0.5f;
            if (!(most > half)) most = half;
        }
        if (left > 1) SPEND(26);
    }
    return most;
}

/* 0x8C06E620: the road of a curve */
static void make_road(kr_ctx *c, uint32_t curve) {
    ENTER(0x8c06e620u);
    FRAME(208);
    const struct curve *v = VIEW(struct curve, curve);
    const vector *from = &VIEW(struct curve_end, v->from)->place, *to = &VIEW(struct curve_end, v->to)->place;
    vector p[4] = {*from, {from->x + v->leaves.x, 0.0f, from->z + v->leaves.z}, {to->x + v->arrives.x, 0.0f, to->z + v->arrives.z}, *to};
    for (uint32_t i = 0; i < 2; i++) {
        if (i) SPEND(309);
        uint32_t end = i ? v->to : v->from;
        const struct curve_end *e = VIEW(struct curve_end, end);
        if (e->model) {
            vector arm = arm_towards(c, e, i ? &v->arrives : &v->leaves), *q = &p[3u * i];
            q->x = e->place.x + arm.x;
            q->z = e->place.z + arm.z;
            q->y = swd_height_at(c, q->x, q->z);
        } else if (!(e->flags & NO_CUTS) && !(v->flags & NOT_CUT_AT << i)) {
            float edge = edge_of_others(c, v, end);
            if (edge != 0.0f) cut_off(c, p, i, whole(edge));
        }
    }
    make_bands(c, p, kind_at(v->road), v->flags);
}
PORT(8c06e620) { make_road(c, c->r[4]); }

/* 0x8C06EEE0 */
void swd_make_roads(kr_ctx *c) {
    ENTER(0x8c06eee0u);
    FRAME(36);
    for (int32_t i = 0; i < *VIEW(int32_t, END_COUNT); i++) {
        if (i) SPEND(50);
        uint32_t end = *VIEW(uint32_t, end_at((uint32_t)i));
        for (uint32_t k = 0; k < VIEW(struct curve_end, end)->count; k++) {
            if (k) SPEND(28);
            uint32_t curve = *VIEW(uint32_t, end + 32u + 4u * k);
            const struct curve *v = VIEW(struct curve, curve);
            if (v->from != end || v->flags & NO_ROAD || !VIEW(struct road_kind, kind_at(v->road))->texture) continue;
            make_road(c, curve);
        }
    }
}
PORT(8c06eee0) { swd_make_roads(c); }
