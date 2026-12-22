/* OpenDemolition's port: the vehicles' own modules. Each of the thirteen has a file with its method, with what its special
 * weapon does and, if it goes neither on four feet nor on two, with how it drives. Here is what several of them need
 * (modules.c).
 *
 * SPDX-License-Identifier: Apache-2.0 (with the project's AI Attribution Addendum)
 */
#ifndef SWD_MODULES_H
#define SWD_MODULES_H

#include "shots.h"
#include "vehicles.h"

/* A vehicle that stands on no feet has something else there, and each something of its own. */
#define WITHOUT_FEET ((uint32_t)offsetof(struct vehicle, feet))
#define BEHIND(vehicle) ((vehicle) + WITHOUT_FEET)

/* This is behind the two feet of one that stands on two. */
struct on_two {
    float step;                                     /* how far its movement goes on in a tick */
    float leans;                                    /* WALKER_LEAN */
    uint32_t parts[3];                              /* objects; some have fewer, or none */
};
#define ON_TWO(vehicle) EDIT(struct on_two, BEHIND(vehicle) + 2u * (uint32_t)sizeof(struct foot))
#define BYTES_ON_TWO (WITHOUT_FEET + 2u * (uint32_t)sizeof(struct foot) + (uint32_t)offsetof(struct on_two, parts))
void swd_set_springs(uint32_t vehicle, int16_t spring, int16_t damping);        /* of those two feet */

/* ---- messages (modules.c) ----------------------------------------------------------------------------------------- */

/* What a method does with the messages it does not treat in a way of its own: what touches a part of the vehicle is told to
 * that first, and when the vehicle goes, its engine stops. */
int32_t swd_usual_answer(kr_ctx *c, uint32_t vehicle, uint32_t message, uint32_t argument);
int32_t swd_tell_part(kr_ctx *c, uint32_t vehicle, uint32_t contact);  /* the answer of the part, or 0 if it is the vehicle */
void swd_start_engine(kr_ctx *c, uint32_t vehicle);         /* so that it can be heard */

void swd_somewhere_on(kr_ctx *c, uint32_t object, vector *at);  /* on a side of a box three quarters as large as its own */

/* Where a vehicle's target is, seen from it, and whether a weapon would hit that: it is nearer than `far` and at least so
 * many times as far ahead as to a side. */
vector swd_target_from(kr_ctx *c, uint32_t vehicle);
int swd_is_ahead(const vector *to, float far, int32_t times);
void swd_aim_straight(kr_ctx *c, matrix *at, uint32_t target);          /* turns a matrix there, if it is more ahead than aside */

/* ---- more ways to drive (gliding.c) ----------------------------------------------------------------------------------- */

/* The Podracer, the Snowspeeder and the Cloud Car glide: the edge of the bounds that is ahead is kept at one height above
 * the ground or a liquid, and no corner of them gets into the ground or a wall. */
struct way_to_glide {
    float hover;                                    /* how high that edge is, */
    int from_middle;                                /* or, with this, a point below the vehicle's middle: 1 or 2, by how it is added up */
    float steep;                                    /* A slope with a normal.y above that is a wall. */
    int halfway;                                    /* A corner is pushed where it is, or half the way to the middle. */
    float slows;                                    /* how much its rising or falling is slowed down near that height, */
    float lifts;                                    /* and how strongly it is lifted far below it */
    float nose;                                     /* how much of its height goes into its nose, */
    int softly;                                     /* and only half of that when it is above it */
    float leans;                                    /* in a curve */
    int level;                                      /* It goes ahead on the map, wherever its nose points. */
    unsigned cycles;
};
void swd_glide(kr_ctx *c, uint32_t vehicle, const struct way_to_glide *how);

/* The STAP and Boba Fett stand on one strut that gives way. */
struct strut {
    vector at;                                      /* its end, seen from the vehicle, */
    float highest, lowest;                          /* how far up that goes, and where it is without a load */
    int16_t spring, damping;
};
_Static_assert(sizeof(struct strut) == 24, "a strut");
struct way_to_hop {
    float levels;                                   /* how strongly its nose goes back to the horizon, */
    float bows;                                     /* and how far that goes down for its speed */
    int lets_go;                                    /* It knows when it has left the ground. */
};
void swd_make_strut(kr_ctx *c, uint32_t vehicle, int16_t damping);
int swd_hop(kr_ctx *c, uint32_t vehicle, const struct way_to_hop *how);        /* Returns 0 if it lies on its back. */

/* It goes ahead, wherever that is, and not sideways for long. */
static inline void swd_keep_ahead(const struct vehicle *v, const vector *ahead, float much, vector *push) {
    float rolls = v->speed.z * ahead->z + (v->speed.x * ahead->x + ahead->y * v->speed.y);
    push->x += (ahead->x * rolls - v->speed.x) * much;
    push->z += (rolls * ahead->z - v->speed.z) * much;
}

/* ---- walking (walking.c) ------------------------------------------------------------------------------------------------- */

/* The AT-ST and the Rancor walk: what is behind the vehicle begins like this. */
struct legs {
    uint32_t feet[2];                               /* objects */
    uint32_t part;                                  /* the AT-ST's head */
    float step, time;                               /* of its movement, by which it goes itself: so much each tick */
    uint8_t what;                                   /* they do */
    uint8_t last;                                   /* the foot that has been heard, 1 or 2 */
    uint8_t still;                                  /* for how many ticks it has not moved */
};
_Static_assert(sizeof(struct legs) == 24, "legs");
enum { STANDS, TURNS, WALKS, FIRES };               /* `what`; a Rancor has more */
enum { TURNING = 0, WALKING = 2, STANDING = 4 };    /* movements */
#define LEGS(vehicle) EDIT(struct legs, BEHIND(vehicle))

struct way_to_walk {
    float levels;                                   /* how strongly it straightens up */
    float starts;                                   /* how fast it turns or goes when it begins to move, */
    float walks, slows;                             /* when it begins to walk, and when it does not any more. Without the first */
                                                    /* it begins when a step has ended, and the other is for the steps. */
    float turning, walking;                         /* how long the steps are for that */
    float over_foot;                                /* how high a foot's middle is */
    float engine;
    float bounces;                                  /* off a wall, or 0: it is stopped there */
    int one_foot;                                   /* Both sound the same, and after a jump the next one is always heard. */
};
void swd_walk(kr_ctx *c, uint32_t vehicle, const struct way_to_walk *how);
void swd_lean(kr_ctx *c, uint32_t vehicle);         /* A dead one lies on the ground, however steep that is. */
void swd_change_steps(kr_ctx *c, uint32_t vehicle, uint32_t movement, uint32_t ticks, uint8_t what);

#endif
