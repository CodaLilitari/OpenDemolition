/* OpenDemolition's port: what the computer does with its vehicles.
 *
 * Every vehicle of the computer hunts a player or looks for something it needs: a weapon, energy, a shield, something
 * against damage. Every so often one routine decides who hunts. Not many do at a time: one, two or three, those who are the
 * nearest. Who has run out of something stops hunting. Each goes along a way over the map (ways.c), takes a new one twice
 * a second, and fires when the weapon itself says that it would hit.
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#include "swd_port.h"
#include "match.h"
#include "shots.h"
#include "sound.h"
#include "terrain.h"
#include "things.h"
#include "vehicles.h"
#include "weapons.h"

#include <math.h>
#include <stdlib.h>

enum { FREES_ITSELF, FINDS_A_WAY, HUNTS, COLLECTS, STARTS };                    /* what a vehicle does */

#define ALMOST_FULL 383                             /* of 512, */
#define LOW 169                                     /* and a third */
#define A_WAY_TAKES 8680u                           /* so long the search for a way may take */
#define MOST_STEERING (1.0f / 6.0f)
#define START_SPEED 0.06984999030828476f

static const vector *place_of(uint32_t object) { return PLACE_IN(&VIEW(struct object, object)->at); }
static uint32_t way_of(uint32_t vehicle) { return vehicle + (uint32_t)offsetof(struct vehicle, way); }
static uint32_t player(uint32_t which) { return *VIEW(uint32_t, PLAYERS + 4u * which); }
static int is_low(const struct object *o) { return (uint16_t)o->strength * 3 < (uint16_t)o->full_strength; }
static void goes_ahead(struct vehicle *v) {
    v->speed.x = v->is.at.m[8] * START_SPEED;
    v->speed.y = 0.0f;
    v->speed.z = v->is.at.m[10] * START_SPEED;
}

/* ---- what is near ------------------------------------------------------------------------------------------------------- */

/* 0x8C07B4E0 and 0x8C07B560: where vehicles begin, the nearest such place and the farthest */
static uint32_t nearest_start(kr_ctx *c, const vector *place) {
    ENTER(0x8c07b4e0u);
    uint32_t result = 0;
    float best = 32767.0f;
    EACH_NODE(node, EXAMPLES, 20) {
        const struct object *o = VIEW(struct object, THING_AT(node));
        if (o->number < 1 || o->number > 31) continue;
        float distance = swd_distance(c, place, &o->place);
        if (!(best > distance)) continue;
        result = THING_AT(node);
        best = distance;
    }
    return result;
}
static uint32_t farthest_start(kr_ctx *c, const vector *place) {
    ENTER(0x8c07b560u);
    uint32_t result = 0;
    float best = 0.0f;
    EACH_NODE(node, EXAMPLES, 20) {
        const struct object *o = VIEW(struct object, THING_AT(node));
        if (o->number < 1 || o->number > 31) continue;
        float distance = swd_distance(c, place, &o->place);
        if (!(distance > best)) continue;
        result = THING_AT(node);
        best = distance;
    }
    return result;
}
PORT(8c07b4e0) { c->r[0] = nearest_start(c, VIEW(vector, c->r[4])); }
PORT(8c07b560) { c->r[0] = farthest_start(c, VIEW(vector, c->r[4])); }

/* 0x8C07B5E0: the nearest thing in a list that is good for something and can be seen */
uint32_t swd_nearest_good_for(kr_ctx *c, uint32_t list, uint32_t flags, const vector *place) {
    ENTER(0x8c07b5e0u);
    uint32_t result = 0;
    float best = 2048.0f;
    EACH_NODE(node, list, 25) {
        const struct object *o = VIEW(struct object, THING_AT(node));
        if (o->number < 32 || !(o->flags & CAN_BE_SEEN) || !(o->flags & flags)) continue;
        float distance = swd_distance(c, place, &o->place);
        if (!(best > distance)) continue;
        result = THING_AT(node);
        best = distance;
    }
    return result;
}
PORT(8c07b5e0) { c->r[0] = swd_nearest_good_for(c, c->r[4], c->r[5], VIEW(vector, c->r[6])); }

/* ---- one vehicle -------------------------------------------------------------------------------------------------------------- */

static int16_t slower(const struct vehicle *v) {
    int throttle = v->throttle - 1;
    return (int16_t)(throttle < -v->top ? -v->top : throttle);
}
static int16_t faster(const struct vehicle *v) {
    int throttle = v->throttle + 1;
    return (int16_t)(throttle < 0 ? 0 : throttle > v->top ? v->top : throttle);
}
static int16_t lets_go(const struct vehicle *v) {
    int16_t throttle = slower(v);
    return throttle > 0 ? 0 : throttle;
}

/* Steers for the next point of its way. Returns how far it has to turn, in full turns. */
static float steer(kr_ctx *c, uint32_t vehicle, float look_ahead) {
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    float turn = (float)swd_follow_way(c, vehicle, way_of(vehicle), v->fast * look_ahead + 1.0f) * (1.0f / 65536.0f);
    v->steer = -MOST_STEERING > turn ? -MOST_STEERING : turn > MOST_STEERING ? MOST_STEERING : turn;
    return turn;
}

/* Every eight ticks, one weapon after the other, as strong as the weapon says it would hit */
static void wish_to_fire(kr_ctx *c, uint32_t vehicle, uint32_t ticks) {
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    if (ticks & 8u) {
        if (!v->shot && v->weapon && !VIEW(struct object, v->weapon)->number)
            v->shot = (uint8_t)swd_send(c, v->weapon, WOULD_HIT, vehicle);
    } else if (!v->special) {
        if (!v->special_waits && v->is.flags & CAN_BE_SEEN && v->energy > 2 * strengths_of(THE_GUN)->costs[3] &&
            swd_send(c, vehicle, WOULD_HIT, vehicle)) {
            v->special = 4;
        } else {
            v->special = (uint8_t)swd_send(c, v->gun, WOULD_HIT, vehicle);
        }
    }
}

/* 0x8C07B660: once it is on open ground, it is there for the others, too */
static void find_a_way(kr_ctx *c, uint32_t vehicle) {
    ENTER(0x8c07b660u);
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    if (swd_way_at(c, v->is.at.m[12], v->is.at.m[14])) {
        swd_new_way(c, way_of(vehicle), place_of(vehicle), place_of(v->target), A_WAY_TAKES, 0);
        v->is.what = COLLECTS;
        v->is.flags &= ~(uint32_t)GONE;
    }
    v->steer = 0.0f;
    v->throttle = 60;
}
PORT(8c07b660) { find_a_way(c, c->r[4]); }

/* 0x8C07B6E0: for the first second they all drive straight on. */
static void start(kr_ctx *c, uint32_t vehicle) {
    ENTER(0x8c07b6e0u);
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    if (*VIEW(int32_t, FRAMES) > 60) v->is.what = FINDS_A_WAY;
    v->steer = 0.0f;
    v->throttle = 60;
}
PORT(8c07b6e0) { start(c, c->r[4]); }

/* Whether it is time to look where to go: every 128 ticks, unless it is in the air and on its way */
static int looks_around(const struct vehicle *v, uint32_t ticks) {
    return ticks % 128u == 0 && (v->way.state <= 0 || v->is.flags & ON_GROUND);
}

/* 0x8C07B720. Two random numbers are drawn and not used; once they may have kept it from aiming too well. */
static void hunt(kr_ctx *c, uint32_t vehicle) {
    ENTER(0x8c07b720u);
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    uint32_t ticks = *VIEW(uint32_t, FRAMES) - v->is.phase;
    if (looks_around(v, ticks)) {
        swd_random(c);
        swd_random(c);
        swd_new_way(c, way_of(vehicle), place_of(vehicle), place_of(v->target), A_WAY_TAKES, 0);
    }
    float turn = steer(c, vehicle, 64.0f);
    if (fabsf(turn) > 1.0f / 12.0f && v->fast > 0.04656665772199631f) v->throttle = lets_go(v);
    else v->throttle = v->fast > 0.10477498173713684f ? slower(v) : faster(v);
    if (ticks % 8u == 0) wish_to_fire(c, vehicle, ticks);
    swd_fire_as_wished(c, vehicle);
}
PORT(8c07b720) { hunt(c, c->r[4]); }

/* What it needs most. Without anything it goes to one of the places where vehicles begin. */
static uint32_t choose_goal(kr_ctx *c, uint32_t vehicle) {
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    const vector *place = place_of(vehicle);
    int low = is_low(&v->is);
    uint32_t goal = 0;
    if (low && !(v->helper && VIEW(struct object, v->helper)->what == 6))
        goal = swd_nearest_good_for(c, ALL, GIVES_HELP, place);
    if (!goal && v->shield <= LOW) goal = swd_nearest_good_for(c, EXAMPLES, FILLS_SHIELD, place);
    if (!goal && !v->weapon) goal = swd_nearest_good_for(c, ALL, GIVES_WEAPON, place);
    if (!goal && v->energy <= LOW) goal = swd_nearest_good_for(c, EXAMPLES, FILLS_ENERGY, place);
    if (!goal) goal = swd_nearest_good_for(c, ALL, GIVES_WEAPON, place);
    if (!goal && low) goal = swd_nearest_good_for(c, ALL, GIVES_STRENGTH, place);
    if (!goal && !v->power) goal = swd_nearest_good_for(c, ALL, GIVES_POWER, place);
    if (!goal) goal = swd_nearest_good_for(c, ALL, GOOD_FOR_ANYTHING, place);
    v->goal = goal;
    if (!goal) return swd_numbered(c, EXAMPLES, swd_random(c) / 8192 + 1, 0);
    v->goal_number = VIEW(struct object, goal)->number;
    return goal;
}

/* 0x8C07B980 */
static void collect(kr_ctx *c, uint32_t vehicle) {
    ENTER(0x8c07b980u);
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    uint32_t ticks = *VIEW(uint32_t, FRAMES) - v->is.phase, goal = v->goal;
    uint32_t good_for = goal ? VIEW(struct object, goal)->flags : 0;
    if (looks_around(v, ticks)) {
        /* It stays where shield or energy are filled up until there is almost enough. */
        int stays = good_for & (FILLS_SHIELD | FILLS_ENERGY) && good_for & CAN_BE_SEEN && swd_node_of(c, EXAMPLES, goal) &&
                    (good_for & FILLS_SHIELD ? v->shield : v->energy) <= ALMOST_FULL;
        if (!stays) goal = choose_goal(c, vehicle);
        good_for = goal ? VIEW(struct object, goal)->flags : 0;
        swd_new_way(c, way_of(vehicle), place_of(vehicle), &VIEW(struct object, goal)->place, A_WAY_TAKES, 0);
    }
    float turn = steer(c, vehicle, 16.0f);
    if (v->way.state >= 0) v->throttle = v->fast > 0.13969998061656952f ? slower(v) : faster(v);
    else if (good_for & (FILLS_SHIELD | FILLS_ENERGY) && good_for & CAN_BE_SEEN) v->throttle = (int16_t)-v->top;
    else if (fabsf(turn) > 1.0f / 12.0f && v->fast > START_SPEED) v->throttle = lets_go(v);

    if (ticks % 8u == 0) {
        if (good_for & A_TARGET && !v->special) {   /* It has to be shot open. */
            vector to;
            swd_place_back(c, &v->is.at, place_of(goal), &to);
            if (15.625f > to.z && to.z > (float)(4 * abs(whole(to.x)))) {
                uint32_t from = v->gun, barrel = VIEW(struct object, from)->others[0];
                if (barrel && ++EDIT(struct object, barrel)->what & 1) from = barrel;           /* from both in turns */
                swd_fire_gun(c, vehicle, from, goal, 1);
                return;
            }
        }
        if (v->target) {
            const vector *here = place_of(vehicle), *there = place_of(v->target);
            if (18.75f > fabsf(here->x - there->x) && 18.75f > fabsf(here->y - there->y) &&
                18.75f > fabsf(here->z - there->z)) wish_to_fire(c, vehicle, ticks);
        }
    }
    swd_fire_as_wished(c, vehicle);
}
PORT(8c07b980) { collect(c, c->r[4]); }

/* 0x8C07BEA0 */
void swd_decide(kr_ctx *c, uint32_t vehicle) {
    ENTER(0x8c07bea0u);
    switch (VIEW(struct object, vehicle)->what) {
    case FINDS_A_WAY: find_a_way(c, vehicle); break;
    case HUNTS: hunt(c, vehicle); break;
    case COLLECTS: collect(c, vehicle); break;
    case STARTS: start(c, vehicle); break;
    }
}
PORT(8c07bea0) { swd_decide(c, c->r[4]); }

/* ---- all of them ------------------------------------------------------------------------------------------------------- */

#define SO_MANY_TO_FIND 0x8C1E8800u                 /* int16_t: at a time, */
#define FOUND_NOW       0x8C20C16Cu                 /* uint32_t: and so many there are */
#define LEFT_TO_COME    0x8C20C130u                 /* int8_t[]: how often one of the computer's vehicles comes back, from number 1 on */
#define TIMES           0x8C0ED2ACu                 /* uint32_t */
#define WON             0x8C0E5409u                 /* uint8_t */
#define DROID_KIT       (KITS + 4u * 14u)
#define CAMERA_LEAVES   0x2000000u                  /* flag of a camera: the match is over for it */

/* 0x8C07CA40: more to pick up, each at a place that has nothing now */
static void add_things(kr_ctx *c) {
    ENTER(0x8c07ca40u);
    uint32_t *found = EDIT(uint32_t, FOUND_NOW);
    while (*found < (uint32_t)(int32_t)*VIEW(int16_t, SO_MANY_TO_FIND)) {
        int32_t chance = swd_random(c);
        uint32_t which = (uint32_t)(chance * (int32_t)swd_count(c, EXAMPLES, GIVES_POWER) / 32768);
        if (!swd_put_power(c, GIVES_POWER, swd_pick(c, EXAMPLES, GIVES_POWER, which))) break;
        if (++*found < (uint32_t)(int32_t)*VIEW(int16_t, SO_MANY_TO_FIND)) SPEND(31);
    }
}
PORT(8c07ca40) { add_things(c); }

/* 0x8C07CB00: where they come back as long as there are any left */
static void bring_back(kr_ctx *c) {
    ENTER(0x8c07cb00u);
    for (int32_t number = 1; number <= 6; number++) {
        if (number > 1) SPEND(55);
        int8_t *left = EDIT(int8_t, LEFT_TO_COME + (uint32_t)number - 1u);
        if (*VIEW(int8_t, VEHICLE_OF + (uint32_t)number + 1u) < 0 || !*left || swd_of_kind(c, ALL, A_VEHICLE, number)) continue;
        uint32_t vehicle = swd_make_vehicle(c, number);
        if (!vehicle) continue;
        EDIT(struct object, vehicle)->what = FINDS_A_WAY;
        swd_enter(c, vehicle);
        goes_ahead(EDIT(struct vehicle, vehicle));
        --*left;
    }
}
PORT(8c07cb00) { bring_back(c); }

/* 0x8C07CBE0: six droids (droids.c), each as far away as a vehicle can begin */
static void bring_droids(kr_ctx *c) {
    ENTER(0x8c07cbe0u);
    for (int32_t number = 1; number <= 6; number++) {
        if (number > 1) SPEND(58);
        if (swd_of_kind(c, ALL, A_DROID, number)) continue;
        uint32_t start = farthest_start(c, place_of(player(0)));
        int walks = (*VIEW(uint32_t, OPTIONS) & 0xC00000u) != 0;
        uint32_t droid = swd_make_with_method(c, walks ? WALKING_DROID : FLYING_DROID, *VIEW(uint32_t, DROID_KIT), walks ? 61 : 0,
                                              WITH_MOVEMENT | WITH_SMOOTH_MOVEMENT);
        struct object *d = EDIT(struct object, droid);
        d->number = (int16_t)number;
        d->place = VIEW(struct object, start)->place;
        d->angles = VIEW(struct object, start)->angles;
        swd_enter(c, droid);
    }
}
PORT(8c07cbe0) { bring_droids(c); }

static int is_outside(kr_ctx *c, const matrix *at) {
    float x = at->m[12], z = at->m[14];
    return *VIEW(float, CLIP_FROM_X) > x || x > *VIEW(float, CLIP_TO_X) || *VIEW(float, CLIP_FROM_Z) > z ||
           z > *VIEW(float, CLIP_TO_Z) || VIEW(struct ground, swd_ground_of_cell_at(c, x, z))->what == GROUND_EDGE;
}

/* Begins again at the nearest place where vehicles can */
static void begin_again(kr_ctx *c, uint32_t vehicle) {
    struct vehicle *v = EDIT(struct vehicle, vehicle);
    const struct object *start = VIEW(struct object, nearest_start(c, place_of(vehicle)));
    v->is.angles = start->angles;
    swd_copy_blocks(c, &v->is.at, &start->at, 4);
    v->is.at.m[13] -= v->hover + 0.5f;
    v->is.what = FINDS_A_WAY;
    v->is.flags |= GONE;
    goes_ahead(v);
    v->spin = (vector){0.0f, 0.0f, 0.0f};
}

/* 0x8C07CCC0: what each shall do from now on, and whether the match is over */
struct near_one { uint32_t vehicle, distance; };    /* the square of it */
static void sort(kr_ctx *c, struct near_one *near, int32_t count) {
    for (int swapped = 1; swapped;) {
        swapped = 0;
        for (int32_t i = 1; i < count; i++) {
            if (i > 1) SPEND(50);
            if (near[i - 1].distance <= near[i].distance) continue;
            struct near_one other = near[i];
            near[i] = near[i - 1];
            near[i - 1] = other;
            swapped = 1;
            break;
        }
        if (swapped) SPEND(60);
    }
}

void swd_direct(kr_ctx *c) {
    ENTER(0x8c07ccc0u);
    struct near_one near[16];                       /* those that could hunt */
    int32_t count = 0, hunters = 0, others = 0, players = 0;
    int32_t most = *VIEW(uint32_t, OPTIONS) & 0x20000u ? 3 : *VIEW(uint8_t, DIFFICULTY) ? 2 : 1;
    uint32_t teams = 0, nearest = 0;
    float least = -1.0f;                            /* So none is ever nearer: see below. */
    uint32_t times = ++*EDIT(uint32_t, TIMES);
    if (MODE == 4 || MODE == 10) {
        bring_droids(c);
        return;
    }
    if (MODE == 1 || MODE == 7 || MODE == 5) bring_back(c);

    EACH_NODE(node, ALL, 560) {
        uint32_t vehicle = THING_AT(node);
        struct vehicle *v = EDIT(struct vehicle, vehicle);
        if (v->is.kind != A_VEHICLE) continue;
        if (v->is.number < 0 && MODE != 5) {
            if (v->is.flags & HAS_BURST) continue;
            teams |= 1u << (*VIEW(uint8_t, TEAMS + (uint32_t)~(int32_t)v->is.number) & 31u);
            players++;
            continue;
        }
        others += v->is.number != 0;
        if (!v->is.strength || v->is.flags & FROZEN) continue;
        if (v->is.flags & ON_GROUND && is_outside(c, &v->is.at) && (v->is.what != FINDS_A_WAY || times % 4u == 0)) {
            begin_again(c, vehicle);
            continue;
        }
        if (v->is.what == FINDS_A_WAY || v->is.what == STARTS) {
            v->target = player(0);
            continue;
        }
        if (v->throttle > v->top * 3 / 4 && 0.0069849989376962185f > v->fast) {        /* It is stuck: back, and to one side */
            v->steer = swd_random(c) & 1 ? 1.0f / 24.0f : -1.0f / 24.0f;
            v->throttle = v->top / 4;
            v->is.what = FREES_ITSELF;
            continue;
        }
        if (v->is.number < 0) {                     /* a player's, which the computer drives in a demo */
            v->is.what = v->target ? HUNTS : COLLECTS;
            if (!v->target) v->goal_number = 0;
            continue;
        }
        const vector *place = place_of(vehicle);
        float distance = swd_distance(c, place_of(player(0)), place);
        if (MODE == 5 && least > distance) {
            nearest = vehicle;
            least = distance;
        }
        uint32_t target = player(0);
        if (MODE == 7 || MODE == 8) {
            float other = swd_distance(c, place_of(player(1)), place);
            if (distance > other) {
                target = player(1);
                distance = other;
            }
        }
        v->target = target;
        int needs_nothing = v->weapon && v->shield > LOW && v->energy > LOW && !is_low(&v->is);
        if (v->is.what == HUNTS && !(distance > 31.25f)) {
            hunters++;
            if (needs_nothing && (!(0.03492499515414238f > VIEW(struct vehicle, target)->fast) ||
                                  !(3.125f > swd_distance(c, place_of(target), place)))) continue;
            v->is.what = COLLECTS;                  /* or it is on top of a target that stands still */
            v->goal_number = 0;
            continue;
        }
        if (v->is.what == HUNTS || v->is.what == FREES_ITSELF) {
            v->is.what = COLLECTS;
            v->goal_number = 0;
        } else {
            if (!needs_nothing) continue;
            SPEND(114);
        }
        near[count++] = (struct near_one){vehicle, swd_unsigned(c, distance)};
    }

    if (*VIEW(uint32_t, OPTIONS) & OPTION_THINGS) add_things(c);
    if (MODE == 2 || MODE == 6 || MODE == 9 || *VIEW(uint32_t, NEARLY_OVER)) return;
    if (MODE == 11) {                               /* everybody against everybody */
        if (players <= 1) *EDIT(uint32_t, NEARLY_OVER) = 1;
        return;
    }
    if (MODE > 11) {                                /* two teams */
        if (teams == 3) SPEND(17);
        else *EDIT(uint32_t, NEARLY_OVER) = 1;
        return;
    }
    if (hunters < most) {
        sort(c, near, count);
        for (int32_t i = 0; hunters < most && i < count; i++) {
            if (i) SPEND(20);
            EDIT(struct object, near[i].vehicle)->what = HUNTS;
            hunters++;
        }
    }
    if (!others) {
        EDIT(struct object, VIEW(struct vehicle, player(0))->camera)->flags |= CAMERA_LEAVES;
        if (player(1)) EDIT(struct object, VIEW(struct vehicle, player(1))->camera)->flags |= CAMERA_LEAVES;
        *EDIT(uint8_t, WON) = 1;
        *EDIT(uint32_t, NEARLY_OVER) = 1;
    }
    if (MODE != 5) return;
    /* In a demo the player's vehicle shall go for the nearest one. The game begins its search with a distance of -1, so it
     * finds none, and that vehicle only collects things. */
    struct vehicle *first = EDIT(struct vehicle, player(0));
    if (first->target && VIEW(struct object, first->target)->flags & CAN_BE_SEEN &&
        !(swd_distance(c, place_of(player(0)), place_of(first->target)) - 6.25f > least)) return;
    first->target = nearest;
}
PORT(8c07ccc0) { swd_direct(c); }
