/* OpenDemolition's port: Thermal Detonators. Charged once, twice and three times the weapon drops one, two and three of
 * them. They lie where they fall until a vehicle comes near: then the simple ones go up, and the others jump at it. Charged
 * to the full it is a large one that rolls after whoever is the nearest.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "effects.h"
#include "match.h"
#include "shots.h"
#include "sound.h"
#include "terrain.h"
#include "weapons.h"

#include <stdlib.h>

enum { SOUND_ROLLS = 41, SOUND_DROPPED = 44, SOUND_BANG = 60 };
enum { SHELL = 84, SPARKS = 87 };                   /* effects */
enum { DETONATOR = 52, LARGE_ONE = 53 };            /* pieces of the weapon's kit */
enum { WAKES = 120, LARGE_BURST = 128, BURST = 129, TRAIL = 130 };              /* pieces of the arena's */
#define LYING        0x8C20C1A0u                    /* struct list: those that have been dropped */
#define MOST_LYING   15u
#define FLASH        0x8104080u
#define KICK         0x8C0DE964u                    /* vectors: what the weapon does to its vehicle, */
#define LIFT         0x8C0DE948u                    /* and a detonator to one that touches it */
#define SMALL        0x8C0DE954u

#define IS_LARGE     0x8C0893A0u                    /* methods */
#define IS_DETONATOR 0x8C0898A0u

enum { THROWN = 0x2000000 };                        /* flag: it flies at a target */
struct detonator {
    struct object is;                               /* `place` is none here: x is how fast its size changes, y its size, and */
    uint32_t owner;                                 /* z how fast it rolls. `phase` is how far the weapon was charged. */
    uint32_t target;
    vector flies;
    int16_t count;                                  /* how often it has touched the ground, or how far it is in a wave */
    int16_t until;                                  /* ticks until it looks for a target again */
};
_Static_assert(sizeof(struct detonator) == 192, "a detonator");
enum { FLIES = 0, JUMPS_UP = 16, JUMPS_AT = 32, FLOATS = 64 };                  /* what */

static uint32_t owner_of(const struct detonator *d) { return d->is.flags & HAS_OWNER ? d->owner : 0; }
static uint32_t how_of(const struct detonator *d) { return d->is.flags >> 30 & 1; }
static void set_size(kr_ctx *c, struct detonator *d) {
    vector by = {d->is.place.y, d->is.place.y, d->is.place.y};
    swd_stretch(c, &d->is.at, &by);
}
static void bang(kr_ctx *c, uint32_t object) { swd_play(c, *VIEW(uint32_t, SOUNDS), SOUND_BANG, 1, place_address(object)); }

/* 0x8C0891A0: it falls, and jumps from the ground lower every time. Returns whether it has come to rest. */
static int fall(kr_ctx *c, uint32_t object) {
    ENTER(0x8c0891a0u);
    FRAME(24);
    struct detonator *d = EDIT(struct detonator, object);
    vector *at = swd_at(object), normal;
    at->x += d->flies.x;
    at->y += d->flies.y;
    at->z += d->flies.z;
    if (d->is.flags & THROWN || d->is.what & JUMPS_AT) {
        d->flies.y += 0.00244140625f;
    } else {
        d->flies.x -= d->flies.x * 0.0625f;
        d->flies.z -= d->flies.z * 0.0625f;
        d->flies.y += 0.0008544921875f;
    }
    float height = swd_height_under(c, object, at, &normal, NULL);
    if (*VIEW(float, LIQUID_END) > at->z && height > *VIEW(float, LIQUID)) height = *VIEW(float, LIQUID);
    if (d->is.phase == 3) height -= d->is.radius;
    if (!(at->y > height)) return 0;
    at->y = height;
    d->count++;
    swd_stand(c, &d->is.at, &normal);
    if (0.011641664430499077f > d->flies.y) {
        d->is.flags &= ~(uint32_t)THROWN;
        return 1;
    }
    d->flies.y = -d->flies.y * 0.5f;
    d->flies.x *= 0.25f;
    d->flies.z *= 0.25f;
    return 0;
}
PORT(8c0891a0) { c->r[0] = (uint32_t)fall(c, c->r[4]); }

/* ---- the large one --------------------------------------------------------------------------------------------------------------- */

/* 0x8C089320 */
static void burst(kr_ctx *c, uint32_t object, int32_t strength) {
    ENTER(0x8c089320u);
    FRAME(16);
    swd_shake(c, place_address(object), 15);
    swd_flash(c, place_address(object), FLASH);
    uint32_t light = swd_burst(c, place_address(object), LARGE_BURST, (uint32_t)((strength < 0 ? strength + 3 : strength) >> 2));
    swd_stand_under(c, light, PLACE_IN(&VIEW(struct object, light)->at), &EDIT(struct object, light)->at);
    bang(c, object);
}
PORT(8c089320) { burst(c, c->r[4], (int32_t)c->r[5]); }

static int32_t burst_and_go(kr_ctx *c, uint32_t object) {
    burst(c, object, (uint16_t)VIEW(struct object, object)->full_strength);
    swd_destroy(c, object, 0);
    return -1;
}
static void hit(kr_ctx *c, uint32_t object, uint32_t vehicle) {
    const struct detonator *d = VIEW(struct detonator, object);
    swd_hit_by(c, vehicle, owner_of(d), (uint16_t)d->is.full_strength, strengths_of(THERMAL)->goes_in[3], how_of(d), PLACE_IN(&d->is.at));
}

/* It looks for the nearest vehicle every eight ticks, after the tenth time also for the one it belongs to. Returns whether
 * it is so near that this was the end. */
static int look_around(kr_ctx *c, uint32_t object, struct detonator *d) {
    uint32_t nearest = 0;
    float best = 31.25f;
    d->until = 0;
    if (++d->is.phase > 10) d->is.number = 0;
    EACH_NODE(node, ALL, 34) {
        const struct object *o = VIEW(struct object, THING_AT(node));
        if (o->kind != A_VEHICLE || !(o->flags & CAN_BE_SEEN)) continue;
        float distance = swd_distance(c, PLACE_IN(&o->at), PLACE_IN(&d->is.at));
        if (o->number == d->is.number || !(best > distance)) continue;
        nearest = THING_AT(node);
        best = distance;
    }
    if (4.0f > best) {
        hit(c, object, nearest);
        burst_and_go(c, object);
        return 1;
    }
    d->target = nearest;
    if (nearest) {
        const vector *to = PLACE_IN(&VIEW(struct object, nearest)->at);
        vector way = {to->x - d->is.at.m[12], 0.0f, to->z - d->is.at.m[14]};
        d->is.place.z = -1820.0f;
        float fast = -d->is.radius * -1820.0f;
        fast = (fast + fast) * 0.00004793690095539205f;                         /* as fast as something that large rolls */
        swd_direction_of(c, &way, &way);
        d->flies.x = fast * way.x;
        d->flies.z = fast * way.z;
        d->is.angles.y = (float)swd_angle(c, way.x, way.z);
        if (!d->is.sound) d->is.sound = (uint8_t)swd_play(c, *VIEW(uint32_t, SOUNDS), SOUND_ROLLS, 2, place_address(object));
    } else {
        d->flies = (vector){0.0f, 0.0008544921875f, 0.0f};
    }
    return 0;
}

static int32_t large_ticks(kr_ctx *c, uint32_t object, struct detonator *d) {
    vector *at = swd_at(object), normal;
    if (d->is.what && ++d->until > 7 && look_around(c, object, d)) return -1;
    if (!d->is.what && fall(c, object)) {
        d->is.what++;
        d->until = 60;
        d->is.place.x = 0.0016666667070239782f;                                 /* and grows from now on */
    } else if (d->is.what) {
        float height = swd_height_under(c, object, at, &normal, NULL);
        if (at->y + d->is.radius > height) {
            at->y = height - d->is.radius;
            d->flies.y = 0.0f;
        }
        at->x += d->flies.x;
        at->y += d->flies.y;
        at->z += d->flies.z;
        d->flies.y += 0.0008544921875f;
    }
    if (*VIEW(float, LIQUID_END) > at->z && at->y > *VIEW(float, LIQUID) + 0.15625f) at->y = *VIEW(float, LIQUID) - d->is.radius;
    float *grows = &d->is.place.x, *size = &d->is.place.y, *rolls = &d->is.place.z;
    if (!d->is.what) {
        if (*grows == 0.0f) return 0;
        *size += *grows;
        if (*size > 1.0f) {
            *size = 1.0f;
            *grows = 0.0f;
        }
        swd_turn_in_place(c, object);
    } else {
        if (*rolls == 0.0f) return 0;
        d->is.angles.x += *rolls;
        swd_turn_in_place(c, object);
        if (*grows != 0.0f) {
            *size += *grows;
            if (*size > 2.0f) {
                *size = 2.0f;
                *grows = 0.0f;
            }
        }
        d->is.radius = *size * 0.3620539903640747f;
    }
    set_size(c, d);
    return 0;
}

/* 0x8C0893A0 */
static int32_t large(kr_ctx *c, uint32_t object, uint32_t message, uint32_t argument) {
    ENTER(0x8c0893a0u);
    FRAME(68);
    struct detonator *d = EDIT(struct detonator, object);
    switch (message) {
    case TICK:
        return large_ticks(c, object, d);
    case TOUCHES: {
        uint32_t other = VIEW(struct contact, argument)->other;
        uint8_t kind = VIEW(struct object, other)->kind;
        if (!kind) return 1;
        if (kind == A_VEHICLE) hit(c, object, other);
        return burst_and_go(c, object);
    }
    case TIME_IS_UP:
        return burst_and_go(c, object);
    case END:
        swd_remove(c, LYING, object);
        swd_stop_sound(c, d->is.sound);
        return 0;
    }
    return 0;
}
PORT(8c0893a0) { c->r[0] = (uint32_t)large(c, c->r[4], c->r[5], c->r[6]); }

/* ---- the others -------------------------------------------------------------------------------------------------------------------- */

static void light_up(kr_ctx *c, const struct detonator *d) {
    uint32_t light = swd_make(c, *VIEW(uint32_t, KITS), WAKES, sizeof(struct object), WITH_MOVEMENT);
    struct object *l = EDIT(struct object, light);
    l->flags = IS_TOLD | GONE | FACES_US | MOVES;
    l->kind = A_WEAPON;
    l->method = A_LIGHT;
    swd_copy_blocks(c, &l->at, &d->is.at, 4);
    swd_enter_lists(c, light);
}

/* Lies on the ground from now on. A strong one becomes small and vanishes, and one of its parts shows where it is. */
static void lie(kr_ctx *c, uint32_t object, struct detonator *d) {
    d->is.place.y = 1.0f;
    d->is.place.x = -0.03333333507180214f;
    swd_is_not_told(c, object);
    swd_is_told_now(c, object);
    for (uint32_t part = d->is.child; part;) {
        struct object *p = EDIT(struct object, part);
        if (p->number == 1) {
            p->flags |= GONE;
        } else if (p->number == 2) {
            p->flags &= ~(uint32_t)GONE;
            p->radius = 10.0f;
            d->is.radius = 10.0f;
        }
        part = p->sibling;
        if (part) SPEND(40);
    }
}
static int32_t come_to_rest(kr_ctx *c, uint32_t object, struct detonator *d) {
    const float *at = &d->is.at.m[12];
    if (!d->is.phase && *VIEW(float, LIQUID_END) > at[2] && !(*VIEW(float, LIQUID) > at[1])) {
        d->is.what |= FLOATS;
        d->count = 0;
    } else {
        swd_is_not_told(c, object);
    }
    if (d->is.phase && !d->is.what) {
        lie(c, object, d);
    } else if (d->is.what & JUMPS_AT) {
        swd_flash(c, own_place_address(object), FLASH);
        uint32_t light = swd_burst(c, place_address(object), BURST, (uint16_t)d->is.strength);
        const float *there = &VIEW(struct object, light)->at.m[12];
        swd_stand_on_ground(c, &EDIT(struct object, light)->at, there[0], there[2]);
        bang(c, object);
        swd_destroy(c, object, 0);
        return -1;
    } else {
        d->is.number = 0;                           /* From now on it can hit the one it belongs to. */
    }
    d->is.flags |= STAYS | NOT_WITH_TREE;
    if (d->is.flags & HAS_OWNER) swd_set_timer(c, object, 120);
    return 0;
}

static int32_t ticks(kr_ctx *c, uint32_t object, struct detonator *d) {
    float *shrinks = &d->is.place.x, *size = &d->is.place.y;
    if (*shrinks != 0.0f) {
        *size += *shrinks;
        if (0.10000000149011612f > *size) {
            light_up(c, d);
            *shrinks = 0.0f;
            *size = 1.0f;
            d->is.place.z = 0.0f;
            d->is.flags |= UNSEEN;
            if (!(d->is.what & FLOATS)) swd_is_not_told(c, object);
            d->is.number = 0;
        }
        swd_turn_in_place(c, object);
        set_size(c, d);
        if (!(d->is.what & FLOATS)) return 0;
    }
    if (d->is.what & FLOATS) {
        d->is.at.m[13] = 0.078125f * kr_turn_sine((uint32_t)whole((float)d->count)) + *VIEW(float, LIQUID);
        d->count += 546;
        return 0;
    }
    if (d->is.what != FLIES && d->is.what != JUMPS_UP && d->is.what != JUMPS_AT) {
        if ((int8_t)d->is.what > JUMPS_UP) SPEND(6);
        return 0;
    }
    if (fall(c, object)) return come_to_rest(c, object, d);
    if (!(d->is.what & JUMPS_AT) || *VIEW(uint32_t, FRAMES) % 4 != 0) return 0;
    uint32_t trail = swd_make(c, *VIEW(uint32_t, KITS), TRAIL, sizeof(struct object), WITH_MOVEMENT);
    struct object *t = EDIT(struct object, trail);
    t->flags |= FACES_US | GONE | MOVES;
    swd_copy_blocks(c, &t->at, VIEW(matrix, swd_in_world(c, object)), 4);
    t->place = *PLACE_IN(&t->at);
    t->method = A_SPLASH;
    swd_enter_second(c, trail);
    return 0;
}

/* It goes up where it is. */
static int32_t go_up(kr_ctx *c, uint32_t object) {
    swd_remove(c, LYING, object);
    bang(c, object);
    uint32_t shell = swd_effect(c, place_address(object), SHELL);
    const float *there = &VIEW(struct object, shell)->at.m[12];
    swd_stand_on_ground(c, &EDIT(struct object, shell)->at, there[0], there[2]);
    swd_effect(c, place_address(object), SPARKS);
    swd_destroy(c, object, 0);
    return -1;
}

/* A vehicle is near: it jumps up, or to where that will be in half a second. */
static void wake(kr_ctx *c, uint32_t object, struct detonator *d, uint32_t vehicle, uint32_t part) {
    light_up(c, d);
    d->is.flags = (d->is.flags | HAS_OWNER) & ~(uint32_t)UNSEEN;
    if (d->is.phase == 1) {
        d->is.what = (uint8_t)((d->is.what & FLOATS) + JUMPS_UP);
        d->flies.y = -0.018798828125f;
    } else {
        d->is.what = (uint8_t)((d->is.what & FLOATS) + JUMPS_AT);
        const struct vehicle *v = VIEW(struct vehicle, vehicle);
        const float *at = &d->is.at.m[12], *there = &v->is.at.m[12];
        vector to = {v->speed.x * 30.0f + there[0] - at[0], *VIEW(float, v->is.bounds + 8u) * 0.5f + (there[1] - at[1]),
                     v->speed.z * 30.0f + there[2] - at[2]};
        float far = swd_direction(c, &to, &to) - 0.10000000149011612f;
        far = 0.0f > far ? 0.0f : far > 5.0f ? 5.0f : far;
        d->flies.y = -(far * 3.0f + 18.0f) * 0.00244140625f;
        d->flies.x = to.x * 0.10477498173713684f;
        d->flies.z = to.z * 0.10477498173713684f;
    }
    int16_t shown = d->is.phase == 1 ? 1 : 3;       /* its part with this number */
    EDIT(struct object, part)->flags |= GONE;
    for (uint32_t child = d->is.child; child;) {
        struct object *o = EDIT(struct object, child);
        if (o->number == shown) {
            SPEND(55);
            o->flags &= ~(uint32_t)GONE;
            break;
        }
        child = o->sibling;
        if (child) SPEND(8);
    }
    swd_is_not_told(c, object);
    swd_is_told_now(c, object);
}

/* It has two boxes around it. */
enum { NEAR_IT = 2, AT_IT = 3 };
static int32_t touches(kr_ctx *c, uint32_t object, struct detonator *d, const struct contact *contact) {
    uint32_t other = contact->other;
    struct object *o = EDIT(struct object, other);
    if (!o->kind) return 1;
    const uint16_t *box = kr_port_view(contact->bounds, 4);                     /* which kind of bounds, and which box */
    if (box[0] != 1 || box[1] > AT_IT) return go_up(c, object);
    if (box[1] == 0) return 0;
    if (box[1] == NEAR_IT) {
        if (o->kind == A_VEHICLE) wake(c, object, d, other, contact->part);
        else SPEND(106);
        return 0;
    }
    if (o->kind != A_VEHICLE) {
        SPEND(52);
        return 0;
    }
    swd_hit_by(c, other, owner_of(d), (uint16_t)d->is.strength, (uint16_t)d->is.full_strength, how_of(d), PLACE_IN(&d->is.at));
    if (box[1] == AT_IT || d->is.flags & THROWN) {
        swd_flash(c, own_place_address(object), FLASH);
        swd_burst(c, place_address(object), BURST, (uint16_t)d->is.strength >> 1);
    } else {
        swd_push_in_world(c, other, VIEW(vector, LIFT), PLACE_IN(&d->is.at));
        if (o->number < 0) swd_rumble_softly(c, ~o->number, 255, 4, 64);
    }
    return go_up(c, object);
}

/* 0x8C0898A0. It belongs to whoever dropped it as long as that lives. */
static int32_t detonator(kr_ctx *c, uint32_t object, uint32_t message, uint32_t argument) {
    ENTER(0x8c0898a0u);
    FRAME(116);
    struct detonator *d = EDIT(struct detonator, object);
    switch (message) {
    case TICK:
        return ticks(c, object, d);
    case TOUCHES:
        return touches(c, object, d, VIEW(struct contact, argument));
    case HURT:
        return go_up(c, object);
    case END:
        swd_remove(c, LYING, object);
        return 0;
    case TIME_IS_UP:
        if (VIEW(struct object, d->owner)->strength) swd_set_timer(c, object, 120);
        else d->is.flags &= ~(uint32_t)HAS_OWNER;
        return 0;
    }
    return 0;
}
PORT(8c0898a0) { c->r[0] = (uint32_t)detonator(c, c->r[4], c->r[5], c->r[6]); }

/* ---- the weapon ------------------------------------------------------------------------------------------------------------------------ */

/* Throws one at a target, if that is near enough. */
static void throw_at(kr_ctx *c, struct detonator *d, uint32_t target, float reach, float high) {
    const vector *to = &VIEW(struct object, target)->place;
    vector way = {to->x - d->is.at.m[12], 0.0f, to->z - d->is.at.m[14]};
    float far = swd_direction(c, &way, &way) - 0.10000000149011612f;
    if (!(reach > far)) return;
    d->flies.y = -(far + far + high) * 0.00244140625f;
    d->flies.x = way.x * 0.20954996347427368f;
    d->flies.z = way.z * 0.20954996347427368f;
    d->is.flags |= THROWN;
}
static void leaves(struct detonator *d, uint32_t vehicle, float up) {
    const vector *speed = &VIEW(struct vehicle, vehicle)->speed;
    const float *down = &d->is.at.m[4];
    d->flies = (vector){speed->x - down[0] * up, speed->y - down[1] * up, speed->z - down[2] * up};
}
static void has_left(kr_ctx *c, uint32_t weapon, uint32_t vehicle, uint32_t object) {
    swd_push(c, vehicle, VIEW(vector, KICK), PLACE_IN(&VIEW(struct object, weapon)->at));
    swd_play(c, *VIEW(uint32_t, SOUNDS), SOUND_DROPPED, 0, place_address(object));
}

static void drop_large(kr_ctx *c, uint32_t weapon, uint32_t vehicle) {
    uint32_t object = swd_make_shot(c, vehicle, weapon, LARGE_ONE, sizeof(struct detonator), 0);
    uint32_t target = VIEW(struct vehicle, vehicle)->target;
    struct detonator *d = EDIT(struct detonator, object);
    d->is.flags = FROM_SPECIAL | HAS_OWNER | BOUNDS_HANG_ON | IS_TOLD | (d->is.movement ? MOVES : 0);
    d->is.full_strength = strengths_of(THERMAL)->takes[3];
    d->is.strength = 0;
    d->is.method = IS_LARGE;
    d->is.phase = 3;
    swd_enter_lists(c, object);
    swd_take_radius(c, object);
    leaves(d, vehicle, 0.02083333395421505f);
    if (target) throw_at(c, d, target, 28.125f, 6.0f);
    swd_stretch(c, &d->is.at, VIEW(vector, SMALL));
    d->is.place = (vector){0.011666666716337204f, 0.30000001192092896f, 0.0f};
    has_left(c, weapon, vehicle, object);
}

static void drop_one(kr_ctx *c, uint32_t weapon, uint32_t vehicle) {
    static const float reach[4] = {9.375f, 15.625f, 21.875f, 28.125f};
    if (!vehicle) vehicle = swd_topmost(c, weapon);
    if (VIEW(struct object, vehicle)->kind != A_VEHICLE) return;
    struct object *w = EDIT(struct object, weapon);
    uint32_t charge = w->phase;
    uint32_t object = swd_make_shot(c, vehicle, weapon, DETONATOR, sizeof(struct detonator), 0);
    struct detonator *d = EDIT(struct detonator, object);
    d->is.flags = HAS_OWNER | BOUNDS_HANG_ON | IS_TOLD | (d->is.movement ? MOVES : 0);
    d->is.strength = strengths_of(THERMAL)->takes[charge];
    d->is.full_strength = strengths_of(THERMAL)->goes_in[charge];
    d->is.method = IS_DETONATOR;
    d->is.phase = (uint8_t)charge;
    swd_enter_lists(c, object);
    swd_add(c, LYING, object);
    if ((int32_t)swd_length_of(c, LYING) > (int32_t)MOST_LYING) swd_send(c, THING_AT(VIEW(struct list, LYING)->first), HURT, 0);
    leaves(d, vehicle, 0.015625f);
    uint32_t left = (uint16_t)w->full_strength;
    if (charge && (left == 1 || left == 2)) {
        float aside = left == 1 ? -1.0f : 1.0f;
        d->flies.x += aside * d->is.at.m[0] * 0.05820832401514053f;
        d->flies.y += aside * d->is.at.m[1] * 0.05820832401514053f;
        d->flies.z += aside * d->is.at.m[2] * 0.05820832401514053f;
    }
    uint32_t target = VIEW(struct vehicle, vehicle)->target;
    if (target) throw_at(c, d, target, reach[charge], 4.0f);
    if (charge && --w->full_strength) swd_set_timer(c, weapon, 12);
    has_left(c, weapon, vehicle, object);
    for (uint32_t part = d->is.child; part;) {
        struct object *p = EDIT(struct object, part);
        p->kind = A_WEAPON;
        if (p->number != 1) p->flags |= GONE;
        part = p->sibling;
        if (part) SPEND(13);
    }
    d->is.place.x = 0.0f;
}

/* What the computer asks: whether to drop one. When somebody is close behind and comes nearer, and now and then for
 * nothing, also where the arena's ways have a mark for it. */
static int32_t would_hit(kr_ctx *c, uint32_t vehicle) {
    const struct vehicle *v = VIEW(struct vehicle, vehicle);
    int32_t dice = swd_random(c);
    if (dice % 1024 == 0) return 1;
    if (dice % 256 == 0 && (uint8_t)swd_way_at(c, v->is.at.m[12], v->is.at.m[14]) == 128) return 1;
    const struct vehicle *t = VIEW(struct vehicle, v->target);
    vector to, way;
    swd_place_back(c, &v->is.at, PLACE_IN(&t->is.at), &to);
    if (!(0.0f > to.z) || !(to.z > -9.375f)) return 0;
    if (abs((int16_t)swd_angle(c, to.x, to.z)) <= 0x6AAA) return 0;
    swd_direction_to(c, &way, PLACE_IN(&t->is.at), PLACE_IN(&v->is.at));
    return (t->speed.z * way.z + (t->speed.x * way.x + t->speed.y * way.y)) * 60.0f > -to.z;
}

/* 0x8C08A080 */
static int32_t weapon(kr_ctx *c, uint32_t object, uint32_t message, uint32_t argument) {
    ENTER(0x8c08a080u);
    FRAME(80);
    struct object *w = EDIT(struct object, object);
    if (message == WOULD_HIT) return would_hit(c, argument);
    if (message != FIRE && message != TIME_IS_UP) return 0;
    if (message == FIRE && swd_charge(argument) == 3) {
        drop_large(c, object, argument);
        return strengths_of(THERMAL)->rest;
    }
    if (message == FIRE) {
        w->phase = (uint8_t)swd_charge(argument);
        w->full_strength = (int16_t)(w->phase + 1);
    }
    drop_one(c, object, argument);
    return strengths_of(THERMAL)->rest;
}
PORT(8c08a080) { c->r[0] = (uint32_t)weapon(c, c->r[4], c->r[5], c->r[6]); }
